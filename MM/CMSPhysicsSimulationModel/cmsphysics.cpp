// cmsphysics.cpp
// Consolidated implementations of CMSChannelProcessor and
// CMSElectroThermalPhysics. Class definitions remain in the original headers.
// The existing function implementations are unchanged.


#include "cmsphysics.h"

#include <QDebug>
#include <QStringList>
#include <cmath>

// ============================================================
// 1. ELECTRICAL CHANNEL DEFINITIONS
// ============================================================

struct CMSChannelDefinition
{
    const char *module;
    const char *voltage;
    const char *current;
    const char *prefix;
    double resistance;
    bool isNegativeRail;
};

static const CMSChannelDefinition channels[] =
{
    // PSU HEALTH STATUS

    {"psu_health_status",
     "rdp_voltage", "rdp_current",
     "rdp", 0.625, false},

    {"psu_health_status",
     "txrx_voltage", "txrx_current",
     "txrx", 3.0, false},

    {"psu_health_status",
     "spa_voltage", "spa_current",
     "spa", 1.25, false},

    {"psu_health_status",
     "spl_voltage", "spl_current",
     "spl", 5.0 / 3.0, false},

    {"psu_health_status",
     "gps_voltage", "gps_current",
     "gps", 5.0 / 1.2, false},

    {"psu_health_status",
     "wgml_voltage", "wgml_current",
     "wgml", 2.0, false},

    {"psu_health_status",
     "wgma_voltage", "wgma_current",
     "wgma", 5.0 / 3.0, false},

    // IFF POWER SUPPLY STATUS

    {"power_supply_status_iff",
     "psc_12v_mon_sts", "psc_12v_curr_sts",
     "iff_plus12v", 7.5, false},

    {"power_supply_status_iff",
     "psc_minus_12v_mon_sts",
     "psc_minus_12v_curr_sts",
     "iff_minus12v", 7.5, true},

    {"power_supply_status_iff",
     "psc_48v_mon_sts", "psc_48v_curr_sts",
     "iff_plus48v", 96.0, false},

    {"power_supply_status_iff",
     "psc_minus_48v_mon_sts",
     "psc_minus_48v_curr_sts",
     "iff_minus48v", 96.0, true},

    {"power_supply_status_iff",
     "psc_5v_mon_sts", "psc_5v_curr_sts",
     "iff_plus5v", 5.0 / 12.0, false}
};

// ============================================================
// 2. CONSTRUCTOR
// ============================================================

CMSChannelProcessor::CMSChannelProcessor()
    : ambientTemperatureC(25.0)
{
}

// ============================================================
// 3. AMBIENT TEMPERATURE
// ============================================================

bool CMSChannelProcessor::setAmbientTemperature(
        double temperatureC)
{
    if (!std::isfinite(temperatureC))
    {
        qWarning() << "Invalid ambient temperature.";
        return false;
    }

    ambientTemperatureC = temperatureC;
    return true;
}

double CMSChannelProcessor::getAmbientTemperature() const
{
    return ambientTemperatureC;
}

// ============================================================
// 4. CALCULATE AND STORE PHYSICS RESULTS
// ============================================================

bool CMSChannelProcessor::calculateAndStore(
        const QString &moduleName,
        const QString &voltageName,
        const QString &currentName,
        const QString &statePrefix,
        double loadResistanceOhm,
        bool isNegativeRail,
        double voltage,
        double current,
        CMSElectricalDriveMode mode,
        double elapsedSeconds,
        CMSCalculatedState &calculatedState)
{
    const QString temperatureName =
        statePrefix + "_component_temperature";

    double previousTemperature = ambientTemperatureC;

    if (calculatedState.hasValue(moduleName, temperatureName))
    {
        previousTemperature = calculatedState.getValue(
                    moduleName, temperatureName);
    }

    // Configure coupled electrical-thermal physics.

    CMSElectroThermalConfig config;

    config.loadResistanceOhm = loadResistanceOhm;
    config.ambientTemperatureC = ambientTemperatureC;
    config.isNegativeRail = isNegativeRail;

    CMSElectroThermalResult result =
            electroThermalPhysics.calculate(
                voltage,
                current,
                mode,
                previousTemperature,
                elapsedSeconds,
                config
            );

    if (!result.valid)
    {
        qWarning() << "Electro-thermal calculation failed:"
                   << moduleName
                   << statePrefix
                   << result.message;

        return false;
    }

    // Store voltage and current.

    if (!calculatedState.setElectricalValues(
            moduleName,
            voltageName,
            currentName,
            result.voltage,
            result.current))
    {
        return false;
    }

    // Store component temperature.

    if (!calculatedState.setValue(
            moduleName,
            temperatureName,
            result.componentTemperature))
    {
        return false;
    }

    // Store electrical power.

    if (!calculatedState.setValue(
            moduleName,
            statePrefix + "_electrical_power",
            result.electricalPower))
    {
        return false;
    }

    // Store internal power loss.

    if (!calculatedState.setValue(
            moduleName,
            statePrefix + "_internal_power_loss",
            result.internalPowerLoss))
    {
        return false;
    }

    // Store effective load resistance.

    if (!calculatedState.setValue(
            moduleName,
            statePrefix + "_load_resistance",
            result.loadResistance))
    {
        return false;
    }

    return true;
}

// ============================================================
// 5. PROCESS ONE ELECTRICAL CHANNEL
// ============================================================

bool CMSChannelProcessor::processChannel(
        const QString &moduleName,
        const QString &voltageName,
        const QString &currentName,
        const QString &statePrefix,
        double nominalResistanceOhm,
        bool isNegativeRail,
        const CMSParameterState &inputState,
        CMSCalculatedState &calculatedState)
{
    // Wait until both voltage and current are available.

    if (!inputState.hasValue(moduleName, voltageName) ||
        !inputState.hasValue(moduleName, currentName))
    {
        qDebug() << "Waiting for initial channel values:"
                 << statePrefix;

        return true;
    }

    const QStringList changed =
            inputState.getChangedParameters();

    const bool voltageChanged =
            changed.contains(voltageName);

    const bool currentChanged =
            changed.contains(currentName);

    const QString channelKey =
            moduleName + "." + statePrefix;

    const bool initialized =
            calculatedState.hasValue(moduleName, voltageName) &&
            calculatedState.hasValue(moduleName, currentName);

    double voltage = 0.0;
    double current = 0.0;

    CMSElectricalDriveMode mode =
            CMSElectricalDriveMode::HoldBoth;

    double baseResistance =
            channelBaseResistances.value(
                channelKey,
                nominalResistanceOhm
            );

    // --------------------------------------------------------
    // CASE 1: INITIALIZE THE CHANNEL
    // --------------------------------------------------------

    if (!initialized)
    {
        voltage = inputState.getValue(
                    moduleName, voltageName);

        current = inputState.getValue(
                    moduleName, currentName);

        // Determine effective resistance from the supplied
        // initial voltage and current when both are nonzero.

        if (std::fabs(voltage) > 1e-6 &&
            std::fabs(current) > 1e-6)
        {
            const CMSElectroThermalConfig defaultConfig;

            const double temperatureFactor =
                    1.0 +
                    defaultConfig.temperatureCoefficientPerC *
                    (ambientTemperatureC -
                     defaultConfig.referenceTemperatureC);

            const double measuredResistance =
                    std::fabs(voltage) / std::fabs(current);

            if (temperatureFactor > 0.1)
            {
                const double adjustedResistance =
                        measuredResistance / temperatureFactor;

                if (std::isfinite(adjustedResistance) &&
                    adjustedResistance > 0.0)
                {
                    baseResistance = adjustedResistance;
                }
            }
        }
    }

    // --------------------------------------------------------
    // CASE 2: CHANNEL ALREADY INITIALIZED
    // --------------------------------------------------------

    else
    {
        // Start with the latest calculated values.

        voltage = calculatedState.getValue(
                    moduleName, voltageName);

        current = calculatedState.getValue(
                    moduleName, currentName);

        // No edit: preserve calculated values.

        if (!voltageChanged && !currentChanged)
        {
            return true;
        }

        // Apply explicitly changed input values.

        if (voltageChanged)
        {
            voltage = inputState.getValue(
                        moduleName, voltageName);
        }

        if (currentChanged)
        {
            current = inputState.getValue(
                        moduleName, currentName);
        }

        // Voltage-only edit:
        // Preserve voltage and calculate current.

        if (voltageChanged && !currentChanged)
        {
            mode = CMSElectricalDriveMode::VoltageDriven;
        }

        // Current-only edit:
        // Preserve current and calculate voltage.

        else if (!voltageChanged && currentChanged)
        {
            mode = CMSElectricalDriveMode::CurrentDriven;
        }

        // Both voltage and current changed:
        // Preserve both supplied values.

        else
        {
            mode = CMSElectricalDriveMode::HoldBoth;

            // Update effective base resistance.

            if (std::fabs(voltage) > 1e-6 &&
                std::fabs(current) > 1e-6)
            {
                const CMSElectroThermalConfig defaultConfig;

                const QString temperatureName =
                        statePrefix + "_component_temperature";

                const double componentTemperature =
                        calculatedState.hasValue(
                            moduleName, temperatureName)
                        ? calculatedState.getValue(
                            moduleName, temperatureName)
                        : ambientTemperatureC;

                const double temperatureFactor =
                        1.0 +
                        defaultConfig.temperatureCoefficientPerC *
                        (componentTemperature -
                         defaultConfig.referenceTemperatureC);

                const double measuredResistance =
                        std::fabs(voltage) / std::fabs(current);

                if (temperatureFactor > 0.1)
                {
                    const double adjustedResistance =
                            measuredResistance / temperatureFactor;

                    if (std::isfinite(adjustedResistance) &&
                        adjustedResistance > 0.0)
                    {
                        baseResistance = adjustedResistance;
                    }
                }
            }
        }
    }

    // --------------------------------------------------------
    // CALCULATE THE UPDATED ELECTRICAL STATE
    // --------------------------------------------------------

    // Applying a new input does not advance simulation time.

    if (!calculateAndStore(
            moduleName,
            voltageName,
            currentName,
            statePrefix,
            baseResistance,
            isNegativeRail,
            voltage,
            current,
            mode,
            0.0,
            calculatedState))
    {
        return false;
    }

    // Store the active drive mode and resistance only after
    // successful calculation.

    channelBaseResistances.insert(
                channelKey, baseResistance);

    channelModes.insert(channelKey, mode);

    return true;
}

// ============================================================
// 6. PROCESS A COMPLETE MODULE UPDATE
// ============================================================

bool CMSChannelProcessor::processModule(
        const QString &moduleName,
        const CMSParameterState &inputState,
        CMSCalculatedState &calculatedState)
{
    bool success = true;

    const QStringList received =
            inputState.getReceivedParameters();

    for (const CMSChannelDefinition &channel : channels)
    {
        if (moduleName != QString::fromLatin1(channel.module))
        {
            continue;
        }

        const QString voltageName =
                QString::fromLatin1(channel.voltage);

        const QString currentName =
                QString::fromLatin1(channel.current);

        // Process only channels whose values were received.

        if (!received.contains(voltageName) &&
            !received.contains(currentName))
        {
            continue;
        }

        if (!processChannel(
                moduleName,
                voltageName,
                currentName,
                QString::fromLatin1(channel.prefix),
                channel.resistance,
                channel.isNegativeRail,
                inputState,
                calculatedState))
        {
            success = false;
        }
    }

    return success;
}

// ============================================================
// 7. ADVANCE ELECTRICAL AND THERMAL SIMULATION TIME
// ============================================================

bool CMSChannelProcessor::advanceTime(
        double timeStepSeconds,
        CMSCalculatedState &calculatedState)
{
    if (!std::isfinite(timeStepSeconds) ||
        timeStepSeconds < 0.0)
    {
        qWarning() << "Invalid simulation time step.";
        return false;
    }

    bool success = true;

    for (const CMSChannelDefinition &channel : channels)
    {
        const QString module =
                QString::fromLatin1(channel.module);

        const QString voltageName =
                QString::fromLatin1(channel.voltage);

        const QString currentName =
                QString::fromLatin1(channel.current);

        const QString prefix =
                QString::fromLatin1(channel.prefix);

        // Skip channels that have not been initialized.

        if (!calculatedState.hasValue(module, voltageName) ||
            !calculatedState.hasValue(module, currentName))
        {
            continue;
        }

        const QString channelKey =
                module + "." + prefix;

        const CMSElectricalDriveMode mode =
                channelModes.value(
                    channelKey,
                    CMSElectricalDriveMode::HoldBoth
                );

        const double baseResistance =
                channelBaseResistances.value(
                    channelKey,
                    channel.resistance
                );

        const double voltage =
                calculatedState.getValue(
                    module, voltageName);

        const double current =
                calculatedState.getValue(
                    module, currentName);

        // Update current, voltage and temperature according
        // to the active drive mode and elapsed simulation time.

        if (!calculateAndStore(
                module,
                voltageName,
                currentName,
                prefix,
                baseResistance,
                channel.isNegativeRail,
                voltage,
                current,
                mode,
                timeStepSeconds,
                calculatedState))
        {
            success = false;
        }
    }

    return success;
}


// ==================================================================
// CMSElectroThermalPhysics implementation (unchanged)
// ==================================================================

#include <cmath>

// ============================================================
// 1. CONSTRUCTOR
// ============================================================

CMSElectroThermalPhysics::CMSElectroThermalPhysics()
{
}


// ============================================================
// 2. TEMPERATURE-DEPENDENT RESISTANCE
// ============================================================

// Formula:
// R(T) = R0 * [1 + alpha * (T - Tref)]

double CMSElectroThermalPhysics::temperatureResistance(
        double baseResistance,
        double temperatureC,
        const CMSElectroThermalConfig &config) const
{
    return baseResistance *
           (1.0 +
            config.temperatureCoefficientPerC *
            (temperatureC -
             config.referenceTemperatureC));
}


// ============================================================
// 3. COUPLED ELECTRICAL-THERMAL CALCULATION
// ============================================================

CMSElectroThermalResult CMSElectroThermalPhysics::calculate(
        double voltage,
        double current,
        CMSElectricalDriveMode driveMode,
        double previousTemperatureC,
        double timeStepSeconds,
        const CMSElectroThermalConfig &config) const
{
    CMSElectroThermalResult result;

    // --------------------------------------------------------
    // STEP 1: VALIDATE INPUT VALUES
    // --------------------------------------------------------

    if (!std::isfinite(voltage) ||
        !std::isfinite(current) ||
        !std::isfinite(previousTemperatureC) ||
        !std::isfinite(timeStepSeconds) ||
        current < 0.0 ||
        timeStepSeconds < 0.0)
    {
        result.message = "Invalid electrical-thermal input.";
        return result;
    }

    // --------------------------------------------------------
    // STEP 2: VALIDATE PHYSICS CONFIGURATION
    // --------------------------------------------------------

    if (!std::isfinite(config.loadResistanceOhm) ||
        !std::isfinite(config.internalResistanceOhm) ||
        !std::isfinite(config.temperatureCoefficientPerC) ||
        !std::isfinite(config.referenceTemperatureC) ||
        !std::isfinite(config.thermalResistanceCPerW) ||
        !std::isfinite(config.thermalCapacitanceJPerC) ||
        !std::isfinite(config.ambientTemperatureC) ||
        config.loadResistanceOhm <= 0.0 ||
        config.internalResistanceOhm < 0.0 ||
        config.thermalResistanceCPerW <= 0.0 ||
        config.thermalCapacitanceJPerC <= 0.0)
    {
        result.message = "Invalid physics configuration.";
        return result;
    }

    // --------------------------------------------------------
    // STEP 3: SET ITERATION PARAMETERS
    // --------------------------------------------------------

    const int maxIterations = 200;
    const double tolerance = 1e-8;

    // Thermal time constant:
    // tau = Rthermal * Cthermal

    const double thermalTimeConstant =
            config.thermalResistanceCPerW *
            config.thermalCapacitanceJPerC;

    if (!std::isfinite(thermalTimeConstant) ||
        thermalTimeConstant <= 0.0)
    {
        result.message = "Invalid thermal time constant.";
        return result;
    }

    // Exponential decay factor:
    // exp(-dt / tau)

    const double decayFactor =
            std::exp(-timeStepSeconds /
                     thermalTimeConstant);

    double temperatureEstimate =
            previousTemperatureC;

    bool converged = false;

    // Preserve negative voltage polarity
    // for negative IFF power supply rails.

    const double railSign =
            config.isNegativeRail
            ? -1.0
            : ((voltage < 0.0) ? -1.0 : 1.0);

    // --------------------------------------------------------
    // STEP 4: ITERATIVE ELECTRICAL-THERMAL FEEDBACK
    // --------------------------------------------------------

    for (int iteration = 0;
         iteration < maxIterations;
         ++iteration)
    {
        // Calculate effective load resistance
        // at the estimated component temperature.

        const double loadR =
                temperatureResistance(
                    config.loadResistanceOhm,
                    temperatureEstimate,
                    config
                );

        // Calculate internal resistance
        // at the estimated temperature.

        const double internalR =
                temperatureResistance(
                    config.internalResistanceOhm,
                    temperatureEstimate,
                    config
                );

        // Validate resistances.

        if (!std::isfinite(loadR) ||
            !std::isfinite(internalR) ||
            loadR <= 0.0 ||
            internalR < 0.0)
        {
            result.message =
                    "Temperature-dependent resistance failed.";

            return result;
        }

        // ----------------------------------------------------
        // STEP 4A: CALCULATE VOLTAGE AND CURRENT
        // ----------------------------------------------------

        double newVoltage = voltage;
        double newCurrent = current;

        // Voltage-driven:
        // Voltage remains fixed.
        // Current = |Voltage| / Resistance.

        if (driveMode ==
            CMSElectricalDriveMode::VoltageDriven)
        {
            newCurrent =
                    std::fabs(voltage) / loadR;
        }

        // Current-driven:
        // Current remains fixed.
        // Voltage = Current * Resistance.

        else if (driveMode ==
                 CMSElectricalDriveMode::CurrentDriven)
        {
            newVoltage =
                    railSign * current * loadR;
        }

        // HoldBoth:
        // Keep the supplied voltage and current.

        // ----------------------------------------------------
        // STEP 4B: CALCULATE INTERNAL POWER LOSS
        // ----------------------------------------------------

        // Ploss = I^2 * Rinternal

        const double powerLoss =
                newCurrent *
                newCurrent *
                internalR;

        // ----------------------------------------------------
        // STEP 4C: CALCULATE EQUILIBRIUM TEMPERATURE
        // ----------------------------------------------------

        // Teq = Tambient + Ploss * Rthermal

        const double equilibriumTemperature =
                config.ambientTemperatureC +
                powerLoss *
                config.thermalResistanceCPerW;

        // ----------------------------------------------------
        // STEP 4D: CALCULATE TRANSIENT TEMPERATURE
        // ----------------------------------------------------

        // Tnew = Teq +
        //        (Tprevious - Teq) * exp(-dt / tau)

        const double newTemperature =
                equilibriumTemperature +
                (previousTemperatureC -
                 equilibriumTemperature) *
                decayFactor;

        // ----------------------------------------------------
        // STEP 4E: VALIDATE CALCULATED VALUES
        // ----------------------------------------------------

        if (!std::isfinite(newVoltage) ||
            !std::isfinite(newCurrent) ||
            !std::isfinite(powerLoss) ||
            !std::isfinite(equilibriumTemperature) ||
            !std::isfinite(newTemperature))
        {
            result.message =
                    "Electrical-thermal numerical calculation failed.";

            return result;
        }

        // ----------------------------------------------------
        // STEP 4F: CHECK TEMPERATURE CONVERGENCE
        // ----------------------------------------------------

        const double difference =
                std::fabs(newTemperature -
                          temperatureEstimate);

        temperatureEstimate = newTemperature;

        result.iterations = iteration + 1;

        if (difference < tolerance)
        {
            converged = true;
            break;
        }
    }

    // --------------------------------------------------------
    // STEP 5: CHECK ITERATION RESULT
    // --------------------------------------------------------

    if (!converged)
    {
        result.message =
                "Electrical-thermal iteration did not converge.";

        return result;
    }

    // --------------------------------------------------------
    // STEP 6: CALCULATE FINAL RESISTANCES
    // --------------------------------------------------------

    result.loadResistance =
            temperatureResistance(
                config.loadResistanceOhm,
                temperatureEstimate,
                config
            );

    result.internalResistance =
            temperatureResistance(
                config.internalResistanceOhm,
                temperatureEstimate,
                config
            );

    if (!std::isfinite(result.loadResistance) ||
        !std::isfinite(result.internalResistance) ||
        result.loadResistance <= 0.0 ||
        result.internalResistance < 0.0)
    {
        result.message = "Invalid final resistance.";
        return result;
    }

    // --------------------------------------------------------
    // STEP 7: CALCULATE FINAL VOLTAGE AND CURRENT
    // --------------------------------------------------------

    result.voltage = voltage;
    result.current = current;

    // Voltage-driven mode.

    if (driveMode ==
        CMSElectricalDriveMode::VoltageDriven)
    {
        result.current =
                std::fabs(voltage) /
                result.loadResistance;
    }

    // Current-driven mode.

    else if (driveMode ==
             CMSElectricalDriveMode::CurrentDriven)
    {
        result.voltage =
                railSign *
                current *
                result.loadResistance;
    }

    // HoldBoth mode preserves voltage and current.

    // --------------------------------------------------------
    // STEP 8: CALCULATE ELECTRICAL POWER
    // --------------------------------------------------------

    // P = |V * I|

    result.electricalPower =
            std::fabs(result.voltage *
                      result.current);

    // --------------------------------------------------------
    // STEP 9: CALCULATE FINAL INTERNAL POWER LOSS
    // --------------------------------------------------------

    // Ploss = I^2 * Rinternal

    result.internalPowerLoss =
            result.current *
            result.current *
            result.internalResistance;

    // --------------------------------------------------------
    // STEP 10: SAVE COMPONENT TEMPERATURE
    // --------------------------------------------------------

    result.componentTemperature =
            temperatureEstimate;

    // --------------------------------------------------------
    // STEP 11: VALIDATE FINAL RESULTS
    // --------------------------------------------------------

    if (!std::isfinite(result.voltage) ||
        !std::isfinite(result.current) ||
        !std::isfinite(result.electricalPower) ||
        !std::isfinite(result.internalPowerLoss) ||
        !std::isfinite(result.componentTemperature))
    {
        result.message =
                "Invalid final electro-thermal result.";

        return result;
    }

    // --------------------------------------------------------
    // STEP 12: MARK CALCULATION SUCCESSFUL
    // --------------------------------------------------------

    result.valid = true;

    result.message =
            "Electrical-thermal calculation successful.";

    return result;
}
