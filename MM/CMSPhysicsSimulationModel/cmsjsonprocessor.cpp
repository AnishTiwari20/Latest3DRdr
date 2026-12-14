
#include "cmsjsonprocessor.h"
#include "cmsphysicssimulatormodel.h"
#include "cmsparameterdata.h"
#include "cmsfaultsimulator.h"

#include <QDateTime>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QJsonValue>
#include <QMap>
#include <QSaveFile>
#include <QStringList>

#include <algorithm>
#include <cmath>

namespace {

using ModuleValues = QMap<QString, double>;
using GroupedValues = QMap<QString, ModuleValues>;

// ============================================================
// 1. COMMON JSON HELPERS
// ============================================================

void setError(QString *error, const QString &message)
{
    if (error)
        *error = message;
}

bool readNumber(const QJsonValue &input, double &number)
{
    bool ok = false;

    if (input.isDouble())
    {
        number = input.toDouble();
        ok = true;
    }
    else if (input.isString())
    {
        number = input.toString().trimmed().toDouble(&ok);
    }

    return ok && std::isfinite(number);
}

bool collectValue(
        const QString &module,
        const QString &parameter,
        const QJsonValue &input,
        const CMSParameterRegistry &registry,
        GroupedValues &grouped,
        QString *error)
{
    // Ignore parameters not used by the physics model.

    if (!registry.contains(module, parameter))
        return true;

    double value = 0.0;

    if (!readNumber(input, value))
    {
        setError(
            error,
            QString("Invalid value for %1.%2")
                .arg(module, parameter)
        );

        return false;
    }

    grouped[module].insert(parameter, value);
    return true;
}

bool collectObject(
        const QString &module,
        const QJsonObject &object,
        const CMSParameterRegistry &registry,
        GroupedValues &grouped,
        QString *error)
{
    for (auto it = object.constBegin();
         it != object.constEnd();
         ++it)
    {
        if (!collectValue(
                module,
                it.key(),
                it.value(),
                registry,
                grouped,
                error))
        {
            return false;
        }
    }

    return true;
}

bool collectIff(
        const QJsonValue &input,
        const CMSParameterRegistry &registry,
        GroupedValues &grouped,
        QString *error)
{
    const QString module = "power_supply_status_iff";

    if (input.isObject())
    {
        return collectObject(
            module,
            input.toObject(),
            registry,
            grouped,
            error
        );
    }

    if (!input.isArray())
    {
        setError(
            error,
            "power_supply_status_iff must be an object or array."
        );

        return false;
    }

    for (const QJsonValue &entry : input.toArray())
    {
        if (!entry.isObject())
        {
            setError(error, "Invalid IFF entry.");
            return false;
        }

        const QJsonObject item = entry.toObject();

        const QString parameter =
                item.value("parameter_id").toString();

        if (!registry.contains(module, parameter))
            continue;

        QJsonValue value = item.value("value");

        if (value.isUndefined())
            value = item.value("nominal");

        if (!collectValue(
                module,
                parameter,
                value,
                registry,
                grouped,
                error))
        {
            return false;
        }
    }

    return true;
}

// ============================================================
// 2. ELECTRICAL CHANNEL DEFINITIONS
// ============================================================

struct Channel
{
    const char *module;
    const char *prefix;
    const char *voltage;
    const char *current;
};

const Channel channels[] =
{
    {"psu_health_status",
     "rdp", "rdp_voltage", "rdp_current"},

    {"psu_health_status",
     "txrx", "txrx_voltage", "txrx_current"},

    {"psu_health_status",
     "spa", "spa_voltage", "spa_current"},

    {"psu_health_status",
     "spl", "spl_voltage", "spl_current"},

    {"psu_health_status",
     "gps", "gps_voltage", "gps_current"},

    {"psu_health_status",
     "wgml", "wgml_voltage", "wgml_current"},

    {"psu_health_status",
     "wgma", "wgma_voltage", "wgma_current"},

    {"power_supply_status_iff",
     "iff_plus12v", "psc_12v_mon_sts",
     "psc_12v_curr_sts"},

    {"power_supply_status_iff",
     "iff_minus12v", "psc_minus_12v_mon_sts",
     "psc_minus_12v_curr_sts"},

    {"power_supply_status_iff",
     "iff_plus48v", "psc_48v_mon_sts",
     "psc_48v_curr_sts"},

    {"power_supply_status_iff",
     "iff_minus48v", "psc_minus_48v_mon_sts",
     "psc_minus_48v_curr_sts"},

    {"power_supply_status_iff",
     "iff_plus5v", "psc_5v_mon_sts",
     "psc_5v_curr_sts"}
};

// ============================================================
// 3. DERIVED PARAMETER THRESHOLDS
// ============================================================

void magnitudeRange(
        double a,
        double b,
        double &lower,
        double &upper)
{
    lower = std::min(std::fabs(a), std::fabs(b));
    upper = std::max(std::fabs(a), std::fabs(b));

    // Handle ranges crossing zero.

    if ((a <= 0.0 && b >= 0.0) ||
        (b <= 0.0 && a >= 0.0))
    {
        lower = 0.0;
    }
}

void setBounds(
        CMSParameterInfo &info,
        double low,
        double high,
        double faultLow,
        double faultHigh,
        const QString &lowFault,
        const QString &highFault)
{
    info.hasRange = true;
    info.hasFaultThresholds = true;

    info.minimum = std::min(low, high);
    info.maximum = std::max(low, high);

    info.faultMin =
            std::min(faultLow, info.minimum);

    info.faultMax =
            std::max(faultHigh, info.maximum);

    info.lowFaultName = lowFault;
    info.highFaultName = highFault;
}

double saturationPressure(double temperature)
{
    return 6.112 *
           std::exp(
               (17.67 * temperature) /
               (temperature + 243.5)
           );
}

// These limits are calculated or simulator-assumed.
// They are not additional ICD hardware limits.

bool derivedInfo(
        const CMSParameterRegistry &registry,
        const QString &module,
        const QString &name,
        CMSParameterInfo &info)
{
    info.moduleName = module;
    info.parameterName = name;

    for (const Channel &channel : channels)
    {
        if (module != QString::fromLatin1(channel.module))
            continue;

        const QString prefix =
                QString::fromLatin1(channel.prefix) + "_";

        if (!name.startsWith(prefix))
            continue;

        if (!registry.contains(module, channel.voltage) ||
            !registry.contains(module, channel.current))
        {
            continue;
        }

        const CMSParameterInfo v =
                registry.getParameterInfo(
                    module, channel.voltage);

        const CMSParameterInfo i =
                registry.getParameterInfo(
                    module, channel.current);

        if (!v.hasRange ||
            !i.hasRange ||
            !v.hasFaultThresholds ||
            !i.hasFaultThresholds ||
            i.minimum <= 0.0 ||
            i.faultMin <= 0.0)
        {
            return false;
        }

        double vnLow, vnHigh;
        double vfLow, vfHigh;

        magnitudeRange(
            v.minimum, v.maximum,
            vnLow, vnHigh
        );

        magnitudeRange(
            v.faultMin, v.faultMax,
            vfLow, vfHigh
        );

        const QString suffix =
                name.mid(prefix.size());

        // Electrical power: P = |V * I|

        if (suffix == "electrical_power")
        {
            setBounds(
                info,
                vnLow * i.minimum,
                vnHigh * i.maximum,
                vfLow * i.faultMin,
                vfHigh * i.faultMax,
                "underpower",
                "overpower"
            );

            return true;
        }

        // Load resistance: R = |V| / I

        if (suffix == "load_resistance")
        {
            setBounds(
                info,
                vnLow / i.maximum,
                vnHigh / i.minimum,
                vfLow / i.faultMax,
                vfHigh / i.faultMin,
                "low_resistance",
                "high_resistance"
            );

            return true;
        }

        // Internal loss: P_loss = I^2 * R_internal
        //
        // The resistance and multiplier ranges
        // below are simulator assumptions.

        if (suffix == "internal_power_loss")
        {
            const double r = 0.05;

            setBounds(
                info,
                i.minimum * i.minimum * r * 0.85,
                i.maximum * i.maximum * r * 1.25,
                i.faultMin * i.faultMin * r * 0.70,
                i.faultMax * i.faultMax * r * 1.40,
                "low_power_loss",
                "high_power_loss"
            );

            return true;
        }

        // Assumed component temperature limits.

        if (suffix == "component_temperature")
        {
            setBounds(
                info,
                0.0, 85.0,
                -20.0, 100.0,
                "undertemperature",
                "overtemperature"
            );

            return true;
        }
    }

    // ========================================================
    // TRMC ENVIRONMENTAL CALCULATED PARAMETERS
    // ========================================================

    if (module == "trmc_health_status")
    {
        if (!registry.contains(
                module, "trmc_temperature") ||
            !registry.contains(
                module, "humidity"))
        {
            return false;
        }

        const CMSParameterInfo t =
                registry.getParameterInfo(
                    module, "trmc_temperature");

        const CMSParameterInfo h =
                registry.getParameterInfo(
                    module, "humidity");

        if (!t.hasRange ||
            !t.hasFaultThresholds ||
            !h.hasRange ||
            !h.hasFaultThresholds)
        {
            return false;
        }

        if (name == "saturation_vapor_pressure")
        {
            setBounds(
                info,
                saturationPressure(t.minimum),
                saturationPressure(t.maximum),
                saturationPressure(t.faultMin),
                saturationPressure(t.faultMax),
                "low_vapor_pressure",
                "high_vapor_pressure"
            );

            return true;
        }

        if (name == "actual_vapor_pressure")
        {
            setBounds(
                info,
                h.minimum / 100.0 *
                    saturationPressure(t.minimum),

                h.maximum / 100.0 *
                    saturationPressure(t.maximum),

                h.faultMin / 100.0 *
                    saturationPressure(t.faultMin),

                h.faultMax / 100.0 *
                    saturationPressure(t.faultMax),

                "low_vapor_pressure",
                "high_vapor_pressure"
            );

            return true;
        }

        if (name == "supersaturated")
        {
            // 0 = Normal
            // 1 = Faulty (supersaturation)

            setBounds(
                info,
                0.0, 0.0,
                0.0, 0.0,
                "invalid_indicator",
                "supersaturation"
            );

            return true;
        }
    }

    return false;
}

CMSParameterFaultStatus assessDerived(
        const CMSParameterRegistry &registry,
        const QString &module,
        const QString &name,
        double value)
{
    CMSParameterInfo info;

    if (derivedInfo(registry, module, name, info))
    {
        const CMSFaultSimulator assessor;

        return assessor.evaluateParameter(info, value);
    }

    // Never silently label an unconfigured
    // derived parameter as NORMAL.

    CMSParameterFaultStatus missing;

    missing.moduleName = module;
    missing.parameterName = name;
    missing.value = value;

    missing.state = CMSHealthState::Faulty;
    missing.faultType = "missing_derived_thresholds";

    return missing;
}

} // namespace

// ============================================================
// 4. CONSTRUCTOR
// ============================================================

CMSJsonProcessor::CMSJsonProcessor()
{
}

// ============================================================
// 5. READ JSON FILE
// ============================================================

bool CMSJsonProcessor::readJsonFile(
        const QString &path,
        QJsonObject &object,
        QString *error) const
{
    QFile file(path);

    if (!file.open(QIODevice::ReadOnly))
    {
        setError(
            error,
            QString("Cannot open JSON file: %1").arg(path)
        );

        return false;
    }

    QJsonParseError parseError;

    const QJsonDocument doc =
            QJsonDocument::fromJson(
                file.readAll(),
                &parseError
            );

    if (parseError.error != QJsonParseError::NoError ||
        !doc.isObject())
    {
        setError(
            error,
            QString("Invalid JSON file: %1")
                .arg(parseError.errorString())
        );

        return false;
    }

    object = doc.object();

    if (error)
        error->clear();

    return true;
}

// ============================================================
// 6. WRITE JSON FILE
// ============================================================

bool CMSJsonProcessor::writeJsonFile(
        const QString &path,
        const QJsonObject &object,
        QString *error) const
{
    // Atomic output replacement.

    QSaveFile file(path);

    if (!file.open(QIODevice::WriteOnly))
    {
        setError(
            error,
            QString("Cannot write JSON file: %1").arg(path)
        );

        return false;
    }

    const QByteArray bytes =
            QJsonDocument(object).toJson(
                QJsonDocument::Indented
            );

    if (file.write(bytes) != bytes.size())
    {
        file.cancelWriting();

        setError(
            error,
            "Incomplete JSON file write."
        );

        return false;
    }

    if (!file.commit())
    {
        setError(
            error,
            QString("Failed to save JSON file: %1").arg(path)
        );

        return false;
    }

    if (error)
        error->clear();

    return true;
}

// ============================================================
// 7. PARSE FRONTEND INPUT
// ============================================================

bool CMSJsonProcessor::parseInput(
        const QJsonObject &request,
        CMSPhysicsSimulatorModel &model,
        QString *error) const
{
    const CMSParameterRegistry &registry =
            model.getRegistry();

    GroupedValues grouped;

    // --------------------------------------------------------
    // FORMAT A: FRONTEND PARAMETER ARRAY
    // --------------------------------------------------------

    if (request.contains("parameters"))
    {
        if (!request.value("parameters").isArray())
        {
            setError(
                error,
                "'parameters' must be an array."
            );

            return false;
        }

        const QJsonArray entries =
                request.value("parameters").toArray();

        for (const QJsonValue &entry : entries)
        {
            if (!entry.isObject())
            {
                setError(error, "Invalid parameter entry.");
                return false;
            }

            const QJsonObject item = entry.toObject();

            const QString module =
                    item.value("module").toString();

            const QString parameter =
                    item.value("parameter").toString();

            if (module.isEmpty() || parameter.isEmpty())
            {
                setError(
                    error,
                    "Parameter entry needs module and parameter."
                );

                return false;
            }

            QJsonValue value =
                    item.value("current_value");

            if (value.isUndefined())
                value = item.value("value");

            if (!collectValue(
                    module,
                    parameter,
                    value,
                    registry,
                    grouped,
                    error))
            {
                return false;
            }
        }
    }

    // --------------------------------------------------------
    // FORMAT B: ICD-STYLE MODULE OBJECTS
    // --------------------------------------------------------

    else
    {
        const QStringList simpleModules =
        {
            "psu_health_status",
            "wgm_health_status",
            "sp_health_status"
        };

        for (const QString &module : simpleModules)
        {
            if (!request.contains(module))
                continue;

            if (!request.value(module).isObject())
            {
                setError(
                    error,
                    QString("Module %1 must be an object.")
                        .arg(module)
                );

                return false;
            }

            if (!collectObject(
                    module,
                    request.value(module).toObject(),
                    registry,
                    grouped,
                    error))
            {
                return false;
            }
        }

        // TRMC temperature and humidity

        if (request.contains("trmc_health_status"))
        {
            if (!request.value(
                    "trmc_health_status").isObject())
            {
                setError(
                    error,
                    "trmc_health_status must be an object."
                );

                return false;
            }

            const QJsonObject trmc =
                    request.value(
                        "trmc_health_status").toObject();

            QJsonObject environmental = trmc;

            if (trmc.contains("TRMC_temp_humidity"))
            {
                if (!trmc.value(
                        "TRMC_temp_humidity").isObject())
                {
                    setError(
                        error,
                        "TRMC_temp_humidity must be an object."
                    );

                    return false;
                }

                environmental =
                        trmc.value(
                            "TRMC_temp_humidity").toObject();
            }

            if (!collectObject(
                    "trmc_health_status",
                    environmental,
                    registry,
                    grouped,
                    error))
            {
                return false;
            }

            // IFF may also be nested inside TRMC.

            if (trmc.contains("power_supply_status_iff"))
            {
                if (!collectIff(
                        trmc.value(
                            "power_supply_status_iff"),
                        registry,
                        grouped,
                        error))
                {
                    return false;
                }
            }
        }

        // IFF may be supplied at the top level.

        if (request.contains("power_supply_status_iff"))
        {
            if (!collectIff(
                    request.value(
                        "power_supply_status_iff"),
                    registry,
                    grouped,
                    error))
            {
                return false;
            }
        }
    }

    // --------------------------------------------------------
    // APPLY RECEIVED NUMERIC PARAMETER UPDATES
    // --------------------------------------------------------

    // TRMC is processed first to update the
    // ambient temperature used by electrical channels.

    const QStringList moduleOrder =
    {
        "trmc_health_status",
        "psu_health_status",
        "power_supply_status_iff",
        "wgm_health_status",
        "sp_health_status"
    };

    for (const QString &module : moduleOrder)
    {
        if (!grouped.contains(module) ||
            grouped.value(module).isEmpty())
        {
            continue;
        }

        const ModuleValues values =
                grouped.value(module);

        const ModuleValues oldValues =
                model.getInputModule(module);

        QStringList edited;

        for (auto it = values.constBegin();
             it != values.constEnd();
             ++it)
        {
            double calculated = 0.0;

            if (!oldValues.contains(it.key()) ||
                oldValues.value(it.key()) != it.value() ||
                !model.getCalculatedValue(
                    module, it.key(), calculated))
            {
                edited.append(it.key());
            }
        }

        if (edited.isEmpty())
            continue;

        if (!model.updateModule(module, values, edited))
        {
            setError(
                error,
                QString("Unable to update module: %1")
                    .arg(module)
            );

            return false;
        }
    }

    // ========================================================
    // PROCESS SCHEDULED FAULT COMMANDS
    // ========================================================

    if (request.contains("simulation"))
    {
        if (!request.value("simulation").isObject())
        {
            setError(
                error,
                "'simulation' must be an object."
            );

            return false;
        }

        const QJsonObject simulation =
                request.value("simulation").toObject();

        if (simulation.contains("scheduled_faults"))
        {
            if (!simulation.value(
                    "scheduled_faults").isArray())
            {
                setError(
                    error,
                    "'scheduled_faults' must be an array."
                );

                return false;
            }

            const QJsonArray faults =
                    simulation.value(
                        "scheduled_faults").toArray();

            for (const QJsonValue &entry : faults)
            {
                if (!entry.isObject())
                {
                    setError(
                        error,
                        "Invalid scheduled fault entry."
                    );

                    return false;
                }

                const QJsonObject fault =
                        entry.toObject();

                const QString module =
                        fault.value("module").toString();

                const QString parameter =
                        fault.value("parameter").toString();

                if (!registry.contains(module, parameter))
                {
                    setError(
                        error,
                        QString("Unknown fault parameter: %1.%2")
                            .arg(module, parameter)
                    );

                    return false;
                }

                // --------------------------------------------
                // NEW FORMAT: OVER / UNDER / OPTIMAL
                // --------------------------------------------


                if (fault.contains("direction"))
                {
                    const QString direction =
                            fault.value("direction")
                            .toString()
                            .trimmed()
                            .toUpper();

                    if (direction != "OVER" &&
                        direction != "UNDER" &&
                        direction != "OPTIMAL")
                    {
                        setError(
                            error,
                            "Direction must be OVER, UNDER or OPTIMAL."
                        );

                        return false;
                    }

                    double seconds = 0.0;

                    const QJsonValue timeValue =
                            fault.value("fault_after_seconds");

                    // OVER and UNDER require a duration.
                    // OPTIMAL accepts a duration too.
                    // For OPTIMAL, omitted time means
                    // immediate restoration.

                    if (timeValue.isUndefined())
                    {
                        if (direction != "OPTIMAL")
                        {
                            setError(
                                error,
                                "fault_after_seconds is required."
                            );

                            return false;
                        }
                    }
                    else if (!readNumber(timeValue, seconds) ||
                             seconds < 0.0)
                    {
                        setError(
                            error,
                            "fault_after_seconds must be nonnegative."
                        );

                        return false;
                    }

                    if (!model.applyFaultCommand(
                            module,
                            parameter,
                            direction,
                            seconds))
                    {
                        setError(
                            error,
                            QString("Fault command rejected: %1.%2")
                                .arg(module, parameter)
                        );

                        return false;
                    }
                }


                // --------------------------------------------
                // LEGACY FORMAT: EXPLICIT TARGET VALUE
                // --------------------------------------------

                else
                {
                    double target = 0.0;
                    double delay = 0.0;

                    QJsonValue delayValue =
                            fault.value("delay_seconds");

                    if (delayValue.isUndefined())
                    {
                        delayValue =
                                fault.value(
                                    "trigger_after_seconds");
                    }

                    if (!readNumber(
                            fault.value("target_value"),
                            target) ||
                        !readNumber(delayValue, delay) ||
                        delay < 0.0 ||
                        !model.scheduleFault(
                            module,
                            parameter,
                            target,
                            delay,
                            fault.value(
                                "description").toString()))
                    {
                        setError(
                            error,
                            QString("Invalid legacy fault: %1.%2")
                                .arg(module, parameter)
                        );

                        return false;
                    }
                }
            }
        }

        // Optional manual simulation-time advancement.

        if (simulation.contains("advance_seconds"))
        {
            double seconds = 0.0;

            if (!readNumber(
                    simulation.value("advance_seconds"),
                    seconds) ||
                seconds < 0.0 ||
                !model.advanceTime(seconds))
            {
                setError(
                    error,
                    "Invalid simulation advance_seconds."
                );

                return false;
            }
        }
    }

    if (error)
        error->clear();

    return true;
}

// ============================================================
// 8. CREATE COMPLETE OUTPUT JSON
// ============================================================

QJsonObject CMSJsonProcessor::createOutput(
        const CMSPhysicsSimulatorModel &model,
        const QString &messageId,
        const QString &scenarioId) const
{
    QJsonObject output;

    output.insert("api_version", "1.0");

    output.insert(
        "message_type",
        "parameter_health_response"
    );

    output.insert(
        "source",
        "CMS_PHYSICS_SIMULATOR"
    );

    output.insert("message_id", messageId);
    output.insert("scenario_id", scenarioId);

    output.insert(
        "timestamp",
        QDateTime::currentDateTimeUtc()
            .toString(Qt::ISODate)
    );

    output.insert(
        "simulation_time_seconds",
        model.getSimulationTime()
    );

    const CMSParameterRegistry &registry =
            model.getRegistry();

    const QList<CMSParameterFaultStatus> assessed =
            model.evaluateAllFaults();

    QJsonArray parameters;
    QJsonArray calculatedParameters;

    QMap<QString, CMSHealthState> moduleStates;

    CMSHealthState worst = CMSHealthState::Normal;

    int normal = 0;
    int degraded = 0;
    int faulty = 0;

    // Track overall and module health across
    // BOTH registered and calculated parameters.

    const auto countState =
        [&](const QString &module, CMSHealthState state)
    {
        if (!moduleStates.contains(module) ||
            static_cast<int>(state) >
            static_cast<int>(
                moduleStates.value(module)))
        {
            moduleStates[module] = state;
        }

        if (static_cast<int>(state) >
            static_cast<int>(worst))
        {
            worst = state;
        }

        if (state == CMSHealthState::Normal)
            ++normal;
        else if (state == CMSHealthState::Degraded)
            ++degraded;
        else
            ++faulty;
    };

    // --------------------------------------------------------
    // REGISTERED PARAMETERS
    // --------------------------------------------------------

    for (const CMSParameterFaultStatus &status : assessed)
    {
        QJsonObject item;

        item.insert(
            "module",
            status.moduleName
        );

        item.insert(
            "parameter",
            status.parameterName
        );

        item.insert(
            "current_value",
            status.value
        );

        item.insert(
            "status",
            healthStateToString(status.state).toUpper()
        );

        item.insert(
            "fault_type",
            status.faultType
        );

        parameters.append(item);

        countState(
            status.moduleName,
            status.state
        );
    }

    // --------------------------------------------------------
    // ADDITIONAL CALCULATED PARAMETERS
    // --------------------------------------------------------

    const QStringList modules =
    {
        "psu_health_status",
        "power_supply_status_iff",
        "trmc_health_status",
        "wgm_health_status",
        "sp_health_status"
    };

    for (const QString &module : modules)
    {
        const ModuleValues calculated =
                model.getCalculatedModule(module);

        for (auto it = calculated.constBegin();
             it != calculated.constEnd();
             ++it)
        {
            // Registered parameters already appear above.

            if (registry.contains(module, it.key()))
                continue;

            const CMSParameterFaultStatus status =
                    assessDerived(
                        registry,
                        module,
                        it.key(),
                        it.value()
                    );

            QJsonObject item;

            item.insert(
                "module",
                module
            );

            item.insert(
                "parameter",
                it.key()
            );

            item.insert(
                "calculated_value",
                it.value()
            );

            item.insert(
                "status",
                healthStateToString(status.state).toUpper()
            );

            item.insert(
                "fault_type",
                status.faultType
            );

            calculatedParameters.append(item);

            countState(module, status.state);
        }
    }

    // --------------------------------------------------------
    // MODULE HEALTH
    // --------------------------------------------------------

    QJsonObject moduleHealth;

    for (auto it = moduleStates.constBegin();
         it != moduleStates.constEnd();
         ++it)
    {
        moduleHealth.insert(
            it.key(),
            healthStateToString(it.value()).toUpper()
        );
    }

    // --------------------------------------------------------
    // FINAL OUTPUT
    // --------------------------------------------------------

    output.insert("parameters", parameters);

    output.insert(
        "parameter_count",
        parameters.size()
    );

    output.insert(
        "calculated_parameters",
        calculatedParameters
    );

    output.insert(
        "calculated_parameter_count",
        calculatedParameters.size()
    );

    output.insert(
        "module_health",
        moduleHealth
    );

    output.insert(
        "overall_status",
        healthStateToString(worst).toUpper()
    );

    QJsonObject summary;

    summary.insert("normal_count", normal);
    summary.insert("degraded_count", degraded);
    summary.insert("faulty_count", faulty);

    output.insert("health_summary", summary);

    return output;
}

// ============================================================
// 9. PROCESS COMPLETE JSON REQUEST
// ============================================================

bool CMSJsonProcessor::processRequest(
        const QByteArray &requestJson,
        CMSPhysicsSimulatorModel &model,
        QByteArray &responseJson,
        QString *error) const
{
    responseJson.clear();

    QJsonParseError parseError;

    const QJsonDocument request =
            QJsonDocument::fromJson(
                requestJson,
                &parseError
            );

    if (parseError.error != QJsonParseError::NoError ||
        !request.isObject())
    {
        setError(
            error,
            QString("Invalid request JSON: %1")
                .arg(parseError.errorString())
        );

        return false;
    }

    const QJsonObject input = request.object();

    if (!parseInput(input, model, error))
        return false;

    const QJsonObject result =
            createOutput(
                model,
                input.value("message_id").toString(),
                input.value("scenario_id").toString()
            );

    responseJson =
            QJsonDocument(result).toJson(
                QJsonDocument::Indented
            );

    if (error)
        error->clear();

    return true;
}
