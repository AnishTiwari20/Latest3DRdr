
#include "cmsphysicssimulatormodel.h"

#include <QDebug>
#include <QtGlobal>
#include <algorithm>
#include <cmath>

// ============================================================
// CONSTRUCTOR AND INITIALIZATION
// ============================================================

CMSPhysicsSimulatorModel::CMSPhysicsSimulatorModel()
{
}

bool CMSPhysicsSimulatorModel::loadThresholdsFromJson(
        const QString &filePath)
{
    return inputState.loadThresholdsFromJson(filePath);
}

bool CMSPhysicsSimulatorModel::initializeNominalValues()
{
    const CMSParameterRegistry &registry =
            inputState.getRegistry();

    const QList<CMSParameterInfo> parameters =
            registry.getAllParameters();

    QMap<QString, QMap<QString, double>> moduleValues;

    for (const CMSParameterInfo &info : parameters)
    {
        if (!std::isfinite(info.nominal))
        {
            qWarning() << "Invalid nominal value:"
                       << info.moduleName
                       << info.parameterName;
            return false;
        }

        moduleValues[info.moduleName].insert(
                    info.parameterName,
                    info.nominal);
    }

    const QStringList moduleOrder =
    {
        "trmc_health_status",
        "psu_health_status",
        "power_supply_status_iff",
        "wgm_health_status",
        "sp_health_status"
    };

    for (const QString &moduleName : moduleOrder)
    {
        if (!moduleValues.contains(moduleName))
            continue;

        const QMap<QString, double> values =
                moduleValues.value(moduleName);

        const QStringList editedParameters =
                values.keys();

        if (!updateModule(
                moduleName,
                values,
                editedParameters))
        {
            qWarning() << "Nominal initialization failed:"
                       << moduleName;
            return false;
        }
    }

    qDebug() << "Nominal initialization completed.";
    qDebug() << "Registered parameters:"
             << registry.parameterCount();

    return true;
}

// ============================================================
// UPDATE RECEIVED PARAMETER VALUES
// ============================================================

bool CMSPhysicsSimulatorModel::updateModule(
        const QString &moduleName,
        const QMap<QString, double> &values)
{
    if (values.isEmpty())
        return false;

    QStringList editedParameters;

    const QMap<QString, double> previousValues =
            inputState.getModuleValues(moduleName);

    for (auto it = values.constBegin();
         it != values.constEnd();
         ++it)
    {
        if (!previousValues.contains(it.key()) ||
            previousValues.value(it.key()) != it.value())
        {
            editedParameters.append(it.key());
        }
    }

    return updateModule(
                moduleName,
                values,
                editedParameters);
}

bool CMSPhysicsSimulatorModel::updateModule(
        const QString &moduleName,
        const QMap<QString, double> &values,
        const QStringList &editedParameters)
{
    if (!inputState.updateParameters(
            moduleName,
            values,
            editedParameters))
    {
        qWarning() << "Input update failed:"
                   << moduleName;
        return false;
    }

    if (moduleName == "psu_health_status" ||
        moduleName == "power_supply_status_iff")
    {
        return channelProcessor.processModule(
                    moduleName,
                    inputState,
                    calculatedState);
    }

    if (moduleName == "trmc_health_status")
        return processTrmcEnvironment();

    if (moduleName == "wgm_health_status")
    {
        return processTemperatureParameter(
                    moduleName,
                    "fpga_junction_temperature");
    }

    if (moduleName == "sp_health_status")
    {
        return processTemperatureParameter(
                    moduleName,
                    "fpga_junction_temperature");
    }

    qWarning() << "Unsupported module:" << moduleName;
    return false;
}

// ============================================================
// TRMC TEMPERATURE / HUMIDITY
// ============================================================

bool CMSPhysicsSimulatorModel::processTrmcEnvironment()
{
    const QString moduleName = "trmc_health_status";
    const QString temperatureName = "trmc_temperature";
    const QString humidityName = "humidity";

    if (!inputState.hasValue(moduleName, temperatureName) ||
        !inputState.hasValue(moduleName, humidityName))
    {
        return true;
    }

    const QStringList changedParameters =
            inputState.getChangedParameters();

    const bool temperatureChanged =
            changedParameters.contains(temperatureName);

    const bool humidityChanged =
            changedParameters.contains(humidityName);

    const bool initialized =
            calculatedState.hasValue(
                moduleName, temperatureName) &&
            calculatedState.hasValue(
                moduleName, humidityName) &&
            calculatedState.hasValue(
                moduleName, "actual_vapor_pressure");

    CMSEnvironmentalResult result;

    if (!initialized)
    {
        result = environmentalPhysics.initialize(
                    inputState.getValue(
                        moduleName, temperatureName),
                    inputState.getValue(
                        moduleName, humidityName));
    }
    else if (temperatureChanged && humidityChanged)
    {
        result = environmentalPhysics.initialize(
                    inputState.getValue(
                        moduleName, temperatureName),
                    inputState.getValue(
                        moduleName, humidityName));
    }
    else if (temperatureChanged)
    {
        result = environmentalPhysics.changeTemperature(
                    inputState.getValue(
                        moduleName, temperatureName),
                    calculatedState.getValue(
                        moduleName, "actual_vapor_pressure"));
    }
    else if (humidityChanged)
    {
        result = environmentalPhysics.changeHumidity(
                    calculatedState.getValue(
                        moduleName, temperatureName),
                    inputState.getValue(
                        moduleName, humidityName));
    }
    else
    {
        return true;
    }

    if (!result.valid)
    {
        qWarning() << "Environmental calculation failed:"
                   << result.message;
        return false;
    }

    if (!calculatedState.setValue(
            moduleName,
            temperatureName,
            result.temperatureC))
        return false;

    if (!calculatedState.setValue(
            moduleName,
            humidityName,
            result.relativeHumidity))
        return false;

    if (!calculatedState.setValue(
            moduleName,
            "actual_vapor_pressure",
            result.actualVaporPressureHpa))
        return false;

    if (!calculatedState.setValue(
            moduleName,
            "saturation_vapor_pressure",
            result.saturationVaporPressureHpa))
        return false;

    if (!calculatedState.setValue(
            moduleName,
            "supersaturated",
            result.supersaturated ? 1.0 : 0.0))
        return false;

    if (!channelProcessor.setAmbientTemperature(
            result.temperatureC))
        return false;

    return true;
}

// ============================================================
// TEMPERATURE PARAMETER PROCESSING
// ============================================================

bool CMSPhysicsSimulatorModel::processTemperatureParameter(
        const QString &moduleName,
        const QString &parameterName)
{
    if (!inputState.hasValue(moduleName, parameterName))
        return false;

    const QStringList changedParameters =
            inputState.getChangedParameters();

    if (!changedParameters.contains(parameterName) &&
        calculatedState.hasValue(moduleName, parameterName))
    {
        return true;
    }

    const double temperature =
            inputState.getValue(moduleName, parameterName);

    return calculatedState.setValue(
                moduleName,
                parameterName,
                temperature);
}

// ============================================================
// CROSS-MODULE THERMAL DEPENDENCIES
// ============================================================

bool CMSPhysicsSimulatorModel::updateCoupledSubsystemTemperatures(
        double elapsedSeconds)
{
    if (!std::isfinite(elapsedSeconds) ||
        elapsedSeconds < 0.0)
        return false;

    if (elapsedSeconds == 0.0)
        return true;

    const double ambientTemperature =
            channelProcessor.getAmbientTemperature();

    const QString psuModule = "psu_health_status";

    // WGM temperature depends on WGML and WGMA power.

    if (calculatedState.hasValue(
            psuModule, "wgml_electrical_power") &&
        calculatedState.hasValue(
            psuModule, "wgma_electrical_power"))
    {
        const double wgmlPower =
                calculatedState.getValue(
                    psuModule, "wgml_electrical_power");

        const double wgmaPower =
                calculatedState.getValue(
                    psuModule, "wgma_electrical_power");

        const double totalPower = wgmlPower + wgmaPower;

        const double thermalResistance = 15.0 / 27.5;
        const double thermalTimeConstant = 80.0;

        double previousTemperature = ambientTemperature;

        if (calculatedState.hasValue(
                "wgm_health_status", "fpga_junction_temperature"))
        {
            previousTemperature =
                    calculatedState.getValue(
                        "wgm_health_status",
                        "fpga_junction_temperature");
        }

        const double equilibriumTemperature =
                ambientTemperature +
                totalPower * thermalResistance;

        const double decayFactor =
                std::exp(
                    -elapsedSeconds / thermalTimeConstant);

        const double newTemperature =
                equilibriumTemperature +
                (previousTemperature - equilibriumTemperature) *
                decayFactor;

        if (!calculatedState.setValue(
                "wgm_health_status",
                "fpga_junction_temperature",
                newTemperature))
            return false;
    }

    // SP FPGA temperature depends on SPA and SPL power.

    if (calculatedState.hasValue(
            psuModule, "spa_electrical_power") &&
        calculatedState.hasValue(
            psuModule, "spl_electrical_power"))
    {
        const double spaPower =
                calculatedState.getValue(
                    psuModule, "spa_electrical_power");

        const double splPower =
                calculatedState.getValue(
                    psuModule, "spl_electrical_power");

        const double totalPower = spaPower + splPower;

        const double thermalResistance = 20.0 / 35.0;
        const double thermalTimeConstant = 60.0;

        double previousTemperature = ambientTemperature;

        if (calculatedState.hasValue(
                "sp_health_status",
                "fpga_junction_temperature"))
        {
            previousTemperature =
                    calculatedState.getValue(
                        "sp_health_status",
                        "fpga_junction_temperature");
        }

        const double equilibriumTemperature =
                ambientTemperature +
                totalPower * thermalResistance;

        const double decayFactor =
                std::exp(
                    -elapsedSeconds / thermalTimeConstant);

        const double newTemperature =
                equilibriumTemperature +
                (previousTemperature - equilibriumTemperature) *
                decayFactor;

        if (!calculatedState.setValue(
                "sp_health_status",
                "fpga_junction_temperature",
                newTemperature))
            return false;
    }

    return true;
}

// ============================================================
// APPLY FAULT VALUES THROUGH THE PHYSICS MODEL
// ============================================================

bool CMSPhysicsSimulatorModel::applyFaultValue(
        const CMSScheduledFault &fault)
{
    QMap<QString, double> values;
    values.insert(fault.parameterName, fault.targetValue);

    QStringList editedParameters;
    editedParameters.append(fault.parameterName);

    if (!updateModule(
            fault.moduleName,
            values,
            editedParameters))
    {
        qWarning() << "Fault application failed:"
                   << fault.moduleName
                   << fault.parameterName;
        return false;
    }

    return true;
}

bool CMSPhysicsSimulatorModel::applyProgressiveFaults(
        double timeSeconds)
{
    const QList<CMSScheduledFault> faults =
            faultSimulator.progressiveFaultsAt(timeSeconds);

    for (const CMSScheduledFault &fault : faults)
    {
        if (!applyFaultValue(fault))
            return false;
    }

    return true;
}

// ============================================================
// ADVANCE SIMULATION TIME
// ============================================================

bool CMSPhysicsSimulatorModel::advanceTime(
        double elapsedSeconds)
{
    if (!std::isfinite(elapsedSeconds) ||
        elapsedSeconds < 0.0)
    {
        qWarning() << "Invalid simulation time step.";
        return false;
    }

    const double startTime =
            faultSimulator.getSimulationTime();

    const double endTime = startTime + elapsedSeconds;

    if (!std::isfinite(endTime))
        return false;

    const double tolerance = 1e-9;

    // Apply faults at the current time.

    if (!applyProgressiveFaults(startTime))
        return false;

    const QList<CMSScheduledFault> initialDueFaults =
            faultSimulator.popDueFaults(startTime);

    for (const CMSScheduledFault &fault : initialDueFaults)
    {
        if (!applyFaultValue(fault))
            return false;
    }

    if (elapsedSeconds == 0.0)
        return true;

    double currentTime = startTime;

    // Advance in steps of at most one second.

    while (currentTime < endTime - tolerance)
    {
        double stepEnd =
                std::min(currentTime + 1.0, endTime);

        double nextTriggerTime = 0.0;

        if (faultSimulator.hasPendingFaultBefore(
                stepEnd,
                nextTriggerTime))
        {
            if (nextTriggerTime > currentTime &&
                nextTriggerTime < stepEnd)
            {
                stepEnd = nextTriggerTime;
            }
        }

        const double timeStep = stepEnd - currentTime;

        if (timeStep <= 0.0 ||
            !std::isfinite(timeStep))
        {
            qWarning() << "Invalid internal simulation step.";
            return false;
        }

        // Advance electrical-thermal physics.

        if (!channelProcessor.advanceTime(
                timeStep,
                calculatedState))
        {
            qWarning() << "Channel time advancement failed.";
            return false;
        }

        // Advance cross-module temperatures.

        if (!updateCoupledSubsystemTemperatures(timeStep))
        {
            qWarning() << "Subsystem thermal update failed.";
            return false;
        }

        currentTime = stepEnd;
        faultSimulator.setSimulationTime(currentTime);

        // Apply gradually changing parameter values.

        if (!applyProgressiveFaults(currentTime))
            return false;

        // Apply scheduled immediate faults.

        const QList<CMSScheduledFault> dueFaults =
                faultSimulator.popDueFaults(currentTime);

        for (const CMSScheduledFault &fault : dueFaults)
        {
            if (!applyFaultValue(fault))
                return false;

            qDebug()
                << "[IMMEDIATE FAULT]"
                << "Time:" << currentTime
                << "Module:" << fault.moduleName
                << "Parameter:" << fault.parameterName
                << "Value:" << fault.targetValue;
        }
    }

    faultSimulator.setSimulationTime(endTime);

    return true;
}

// ============================================================
// SCHEDULE IMMEDIATE FAULT
// ============================================================

bool CMSPhysicsSimulatorModel::scheduleFault(
        const QString &moduleName,
        const QString &parameterName,
        double targetValue,
        double delaySeconds,
        const QString &description)
{
    return faultSimulator.scheduleFault(
                moduleName,
                parameterName,
                targetValue,
                delaySeconds,
                inputState.getRegistry(),
                description);
}

// ============================================================
// SCHEDULE GRADUAL FAULT
// ============================================================

bool CMSPhysicsSimulatorModel::scheduleProgressiveFault(
        const QString &moduleName,
        const QString &parameterName,
        const QString &direction,
        double faultAfterSeconds,
        double marginFraction)
{
    const CMSParameterRegistry &registry =
            inputState.getRegistry();

    if (!registry.contains(moduleName, parameterName))
    {
        qWarning() << "Unknown parameter for fault:"
                   << moduleName
                   << parameterName;
        return false;
    }

    const CMSParameterInfo info =
            registry.getParameterInfo(
                moduleName,
                parameterName);

    double startValue = info.nominal;

    if (calculatedState.hasValue(moduleName, parameterName))
    {
        startValue =
                calculatedState.getValue(
                    moduleName,
                    parameterName);
    }

    // Prevent overlapping schedules for one parameter.

    const QList<CMSScheduledFault> scheduled =
            faultSimulator.getScheduledFaults();

    for (const CMSScheduledFault &fault : scheduled)
    {
        if (fault.moduleName == moduleName &&
            fault.parameterName == parameterName &&
            !fault.triggered)
        {
            qWarning()
                << "Parameter already has a pending fault:"
                << moduleName
                << parameterName;

            return false;
        }
    }

    const bool scheduledSuccessfully =
            faultSimulator.scheduleProgressiveFault(
                moduleName,
                parameterName,
                direction,
                faultAfterSeconds,
                startValue,
                registry,
                marginFraction);

    if (scheduledSuccessfully)
    {
        qDebug()
            << "Progressive fault scheduled:"
            << moduleName
            << parameterName
            << "Direction:" << direction
            << "Fault after:" << faultAfterSeconds
            << "seconds"
            << "Starting value:" << startValue;
    }

    return scheduledSuccessfully;
}

// ============================================================
// NEW: APPLY FRONTEND FAULT COMMAND
// ============================================================


bool CMSPhysicsSimulatorModel::applyFaultCommand(
        const QString &moduleName,
        const QString &parameterName,
        const QString &direction,
        double faultAfterSeconds)
{
    const CMSParameterRegistry &registry =
            inputState.getRegistry();

    // ========================================================
    // STEP 1: VALIDATE PARAMETER
    // ========================================================

    if (!registry.contains(moduleName, parameterName))
    {
        qWarning() << "Unknown parameter:"
                   << moduleName
                   << parameterName;

        return false;
    }

    // ========================================================
    // STEP 2: VALIDATE DIRECTION
    // ========================================================

    const QString command =
            direction.trimmed().toUpper();

    if (command != "OVER" &&
        command != "UNDER" &&
        command != "OPTIMAL")
    {
        qWarning() << "Invalid fault direction:"
                   << command;

        return false;
    }

    // ========================================================
    // STEP 3: VALIDATE TIME
    // ========================================================

    if (!std::isfinite(faultAfterSeconds) ||
        faultAfterSeconds < 0.0)
    {
        qWarning() << "Invalid fault duration:"
                   << faultAfterSeconds;

        return false;
    }

    const CMSParameterInfo info =
            registry.getParameterInfo(
                moduleName,
                parameterName);

    if (command == "OPTIMAL")
    {
        if (!std::isfinite(info.nominal))
            return false;
    }
    else
    {
        if (!info.hasRange ||
            !info.hasFaultThresholds ||
            !std::isfinite(info.minimum) ||
            !std::isfinite(info.maximum) ||
            !std::isfinite(info.faultMin) ||
            !std::isfinite(info.faultMax) ||
            info.minimum > info.maximum ||
            info.faultMin >= info.faultMax ||
            info.faultMin > info.minimum ||
            info.faultMax < info.maximum)
        {
            qWarning() << "Invalid fault thresholds for:"
                       << moduleName
                       << parameterName;

            return false;
        }
    }

    // ========================================================
    // STEP 4: CANCEL PREVIOUS SCHEDULE
    // ========================================================

    // A new command replaces an existing fault
    // only for the selected parameter.
    //
    // Other parameters' scheduled faults continue.

    faultSimulator.cancelFault(
                moduleName,
                parameterName);

    // ========================================================
    // STEP 5: IMMEDIATE OPTIMAL RECOVERY
    // ========================================================

    if (command == "OPTIMAL" &&
        faultAfterSeconds == 0.0)
    {
        QMap<QString, double> values;

        values.insert(
                    parameterName,
                    info.nominal);

        const bool success =
                updateModule(
                    moduleName,
                    values,
                    QStringList() << parameterName);

        if (success)
        {
            qDebug()
                << "[OPTIMAL IMMEDIATE]"
                << moduleName
                << parameterName
                << "Restored to:"
                << info.nominal;
        }

        return success;
    }

    // ========================================================
    // STEP 6: SCHEDULE GRADUAL CHANGE
    // ========================================================

    // OVER: Gradually move toward upper fault region.
    // UNDER: Gradually move toward lower fault region.
    // OPTIMAL: Gradually restore toward nominal.
    //
    // The starting value is obtained from
    // the current calculated parameter state.

    const bool success =
            scheduleProgressiveFault(
                moduleName,
                parameterName,
                command,
                faultAfterSeconds);

    if (success)
    {
        qDebug()
            << "[FAULT COMMAND SCHEDULED]"
            << "Module:" << moduleName
            << "Parameter:" << parameterName
            << "Direction:" << command
            << "Duration:" << faultAfterSeconds;
    }

    return success;
}


// ============================================================
// FAULT MANAGEMENT
// ============================================================

void CMSPhysicsSimulatorModel::clearScheduledFaults()
{
    faultSimulator.clearScheduledFaults();
}

QList<CMSScheduledFault>
CMSPhysicsSimulatorModel::getScheduledFaults() const
{
    return faultSimulator.getScheduledFaults();
}

double CMSPhysicsSimulatorModel::getSimulationTime() const
{
    return faultSimulator.getSimulationTime();
}

// ============================================================
// PARAMETER HEALTH ASSESSMENT
// ============================================================

bool CMSPhysicsSimulatorModel::evaluateParameterFault(
        const QString &moduleName,
        const QString &parameterName,
        CMSParameterFaultStatus &status) const
{
    const CMSParameterRegistry &registry =
            inputState.getRegistry();

    if (!registry.contains(moduleName, parameterName))
        return false;

    if (!calculatedState.hasValue(
            moduleName, parameterName))
        return false;

    const CMSParameterInfo info =
            registry.getParameterInfo(
                moduleName,
                parameterName);

    const double value =
            calculatedState.getValue(
                moduleName,
                parameterName);

    status = faultSimulator.evaluateParameter(info, value);

    return true;
}

QList<CMSParameterFaultStatus>
CMSPhysicsSimulatorModel::evaluateModuleFaults(
        const QString &moduleName) const
{
    return faultSimulator.evaluateModule(
                moduleName,
                inputState.getRegistry(),
                calculatedState);
}

QList<CMSParameterFaultStatus>
CMSPhysicsSimulatorModel::evaluateAllFaults() const
{
    return faultSimulator.evaluateAll(
                inputState.getRegistry(),
                calculatedState);
}

CMSHealthState CMSPhysicsSimulatorModel::getModuleHealthState(
        const QString &moduleName) const
{
    return faultSimulator.getModuleHealthState(
                moduleName,
                inputState.getRegistry(),
                calculatedState);
}

CMSHealthState CMSPhysicsSimulatorModel::getSystemHealthState() const
{
    return faultSimulator.getSystemHealthState(
                inputState.getRegistry(),
                calculatedState);
}

// ============================================================
// ACCESS MODEL VALUES AND PARAMETER REGISTRY
// ============================================================

const CMSParameterRegistry &
CMSPhysicsSimulatorModel::getRegistry() const
{
    return inputState.getRegistry();
}

bool CMSPhysicsSimulatorModel::getCalculatedValue(
        const QString &moduleName,
        const QString &parameterName,
        double &value) const
{
    if (!calculatedState.hasValue(
            moduleName,
            parameterName))
    {
        return false;
    }

    value = calculatedState.getValue(
                moduleName,
                parameterName);

    return true;
}

QMap<QString, double>
CMSPhysicsSimulatorModel::getCalculatedModule(
        const QString &moduleName) const
{
    return calculatedState.getModuleValues(moduleName);
}

QMap<QString, double>
CMSPhysicsSimulatorModel::getInputModule(
        const QString &moduleName) const
{
    return inputState.getModuleValues(moduleName);
}
