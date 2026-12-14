// =============================================================
// MERGED SOURCE: cmsparameterregistry(1).cpp
// Original logic retained unchanged below
// =============================================================

#include "cmsparameterdata.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QJsonParseError>
#include <QDebug>
#include <QtGlobal>

#include <cmath>

// ============================================================
// 1. JSON PARAMETER CONFIGURATION HELPERS
// ============================================================

namespace
{

// Update parameter information from JSON.
//
// Supported fields:
// nominal
// min / max
// operating_min / operating_max
// fault_min / fault_max
// polarity
// low_fault_name
// high_fault_name

bool applyJsonSpec(
        CMSParameterInfo &info,
        const QJsonObject &parameterObject)
{
    // --------------------------------------------------------
    // NOMINAL VALUE
    // --------------------------------------------------------

    if (parameterObject.contains("nominal"))
    {
        const QJsonValue value =
                parameterObject.value("nominal");

        if (!value.isDouble())
        {
            return false;
        }

        info.nominal = value.toDouble();
    }

    // --------------------------------------------------------
    // OPERATING RANGE
    // --------------------------------------------------------

    const bool hasOperatingMin =
            parameterObject.contains("operating_min");

    const bool hasOperatingMax =
            parameterObject.contains("operating_max");

    const bool hasMin =
            parameterObject.contains("min");

    const bool hasMax =
            parameterObject.contains("max");

    if (hasOperatingMin != hasOperatingMax)
    {
        return false;
    }

    if (hasMin != hasMax)
    {
        return false;
    }

    if (hasOperatingMin && hasOperatingMax)
    {
        const QJsonValue minimumValue =
                parameterObject.value("operating_min");

        const QJsonValue maximumValue =
                parameterObject.value("operating_max");

        if (!minimumValue.isDouble() ||
            !maximumValue.isDouble())
        {
            return false;
        }

        const double minimum =
                minimumValue.toDouble();

        const double maximum =
                maximumValue.toDouble();

        info.hasRange = true;

        info.minimum = qMin(minimum, maximum);
        info.maximum = qMax(minimum, maximum);
    }
    else if (hasMin && hasMax)
    {
        const QJsonValue minimumValue =
                parameterObject.value("min");

        const QJsonValue maximumValue =
                parameterObject.value("max");

        if (!minimumValue.isDouble() ||
            !maximumValue.isDouble())
        {
            return false;
        }

        const double minimum =
                minimumValue.toDouble();

        const double maximum =
                maximumValue.toDouble();

        info.hasRange = true;

        info.minimum = qMin(minimum, maximum);
        info.maximum = qMax(minimum, maximum);
    }

    // --------------------------------------------------------
    // FAULT THRESHOLDS
    // --------------------------------------------------------

    const bool hasFaultMin =
            parameterObject.contains("fault_min");

    const bool hasFaultMax =
            parameterObject.contains("fault_max");

    if (hasFaultMin != hasFaultMax)
    {
        return false;
    }

    if (hasFaultMin && hasFaultMax)
    {
        const QJsonValue minimumValue =
                parameterObject.value("fault_min");

        const QJsonValue maximumValue =
                parameterObject.value("fault_max");

        if (!minimumValue.isDouble() ||
            !maximumValue.isDouble())
        {
            return false;
        }

        const double minimum =
                minimumValue.toDouble();

        const double maximum =
                maximumValue.toDouble();

        info.hasFaultThresholds = true;

        info.faultMin = qMin(minimum, maximum);
        info.faultMax = qMax(minimum, maximum);
    }

    // --------------------------------------------------------
    // POLARITY
    // --------------------------------------------------------

    if (parameterObject.contains("polarity"))
    {
        const QJsonValue polarityValue =
                parameterObject.value("polarity");

        if (!polarityValue.isString())
        {
            return false;
        }

        const QString polarity =
                polarityValue.toString()
                .trimmed()
                .toLower();

        if (polarity != "positive" &&
            polarity != "negative")
        {
            return false;
        }

        info.isNegativePolarity =
                (polarity == "negative");
    }

    // --------------------------------------------------------
    // FAULT NAMES
    // --------------------------------------------------------

    if (parameterObject.contains("low_fault_name"))
    {
        const QJsonValue value =
                parameterObject.value("low_fault_name");

        if (!value.isString())
        {
            return false;
        }

        info.lowFaultName = value.toString();
    }

    if (parameterObject.contains("high_fault_name"))
    {
        const QJsonValue value =
                parameterObject.value("high_fault_name");

        if (!value.isString())
        {
            return false;
        }

        info.highFaultName = value.toString();
    }

    // --------------------------------------------------------
    // VALIDATE FINAL CONFIGURATION
    // --------------------------------------------------------

    if (!std::isfinite(info.nominal))
    {
        return false;
    }

    if (info.hasRange)
    {
        if (!std::isfinite(info.minimum) ||
            !std::isfinite(info.maximum) ||
            info.minimum > info.maximum)
        {
            return false;
        }
    }

    if (info.hasFaultThresholds)
    {
        if (!std::isfinite(info.faultMin) ||
            !std::isfinite(info.faultMax) ||
            info.faultMin >= info.faultMax)
        {
            return false;
        }
    }

    // Fault thresholds should enclose
    // the normal operating range.

    if (info.hasRange && info.hasFaultThresholds)
    {
        if (info.faultMin > info.minimum ||
            info.faultMax < info.maximum)
        {
            return false;
        }
    }

    return true;
}

} // namespace


// ============================================================
// 2. CONSTRUCTOR: REGISTER ALL PARAMETERS
// ============================================================

CMSParameterRegistry::CMSParameterRegistry()
{
    // ========================================================
    // A. PSU HEALTH STATUS
    // Total: 14 parameters
    // ========================================================

    // --------------------------------------------------------
    // RDP
    // --------------------------------------------------------

    addParameter(
        "psu_health_status",
        "rdp_voltage",
        "Voltage",
        "V",
        true, 4.5, 5.75, 5.0,
        true, 4.0, 6.25,
        false,
        "undervoltage",
        "overvoltage"
    );

    addParameter(
        "psu_health_status",
        "rdp_current",
        "Current",
        "A",
        true, 4.0, 12.0, 8.0,
        true, 2.0, 14.0,
        false,
        "undercurrent",
        "overcurrent"
    );

    // --------------------------------------------------------
    // TX/RX
    // --------------------------------------------------------

    addParameter(
        "psu_health_status",
        "txrx_voltage",
        "Voltage",
        "V",
        true, 5.5, 6.5, 6.0,
        true, 5.0, 7.0,
        false,
        "undervoltage",
        "overvoltage"
    );

    addParameter(
        "psu_health_status",
        "txrx_current",
        "Current",
        "A",
        true, 1.8, 2.4, 2.0,
        true, 1.2, 3.0,
        false,
        "undercurrent",
        "overcurrent"
    );

    // --------------------------------------------------------
    // SPA
    // --------------------------------------------------------

    addParameter(
        "psu_health_status",
        "spa_voltage",
        "Voltage",
        "V",
        true, 4.5, 5.5, 5.0,
        true, 4.0, 6.0,
        false,
        "undervoltage",
        "overvoltage"
    );

    addParameter(
        "psu_health_status",
        "spa_current",
        "Current",
        "A",
        true, 3.5, 4.5, 4.0,
        true, 2.5, 5.5,
        false,
        "undercurrent",
        "overcurrent"
    );

    // --------------------------------------------------------
    // SPL
    // --------------------------------------------------------

    addParameter(
        "psu_health_status",
        "spl_voltage",
        "Voltage",
        "V",
        true, 4.5, 5.5, 5.0,
        true, 4.0, 6.0,
        false,
        "undervoltage",
        "overvoltage"
    );

    addParameter(
        "psu_health_status",
        "spl_current",
        "Current",
        "A",
        true, 2.5, 3.5, 3.0,
        true, 1.5, 4.5,
        false,
        "undercurrent",
        "overcurrent"
    );

    // --------------------------------------------------------
    // GPS
    // --------------------------------------------------------

    addParameter(
        "psu_health_status",
        "gps_voltage",
        "Voltage",
        "V",
        true, 4.5, 5.5, 5.0,
        true, 4.0, 6.0,
        false,
        "undervoltage",
        "overvoltage"
    );

    addParameter(
        "psu_health_status",
        "gps_current",
        "Current",
        "A",
        true, 1.0, 1.5, 1.2,
        true, 0.5, 2.0,
        false,
        "undercurrent",
        "overcurrent"
    );

    // --------------------------------------------------------
    // WGML
    // --------------------------------------------------------

    addParameter(
        "psu_health_status",
        "wgml_voltage",
        "Voltage",
        "V",
        true, 4.5, 5.5, 5.0,
        true, 4.0, 6.0,
        false,
        "undervoltage",
        "overvoltage"
    );

    addParameter(
        "psu_health_status",
        "wgml_current",
        "Current",
        "A",
        true, 2.0, 3.0, 2.5,
        true, 1.0, 4.0,
        false,
        "undercurrent",
        "overcurrent"
    );

    // --------------------------------------------------------
    // WGMA
    // --------------------------------------------------------

    addParameter(
        "psu_health_status",
        "wgma_voltage",
        "Voltage",
        "V",
        true, 4.5, 5.5, 5.0,
        true, 4.0, 6.0,
        false,
        "undervoltage",
        "overvoltage"
    );

    addParameter(
        "psu_health_status",
        "wgma_current",
        "Current",
        "A",
        true, 2.5, 3.5, 3.0,
        true, 1.5, 4.5,
        false,
        "undercurrent",
        "overcurrent"
    );


    // ========================================================
    // B. IFF POWER SUPPLY STATUS
    // Total: 10 parameters
    // ========================================================

    // --------------------------------------------------------
    // +12V
    // --------------------------------------------------------

    addParameter(
        "power_supply_status_iff",
        "psc_12v_mon_sts",
        "Voltage",
        "V",
        true, 11.5, 12.5, 12.0,
        true, 10.5, 13.5,
        false,
        "undervoltage",
        "overvoltage"
    );

    addParameter(
        "power_supply_status_iff",
        "psc_12v_curr_sts",
        "Current",
        "A",
        true, 1.0, 2.0, 1.6,
        true, 0.5, 2.5,
        false,
        "undercurrent",
        "overcurrent"
    );

    // --------------------------------------------------------
    // -12V
    // --------------------------------------------------------

    addParameter(
        "power_supply_status_iff",
        "psc_minus_12v_mon_sts",
        "Voltage",
        "V",
        true, -12.5, -11.5, -12.0,
        true, -13.5, -10.5,
        true,
        "overvoltage",
        "undervoltage"
    );

    addParameter(
        "power_supply_status_iff",
        "psc_minus_12v_curr_sts",
        "Current",
        "A",
        true, 1.0, 2.0, 1.6,
        true, 0.5, 2.5,
        false,
        "undercurrent",
        "overcurrent"
    );

    // --------------------------------------------------------
    // +48V
    // --------------------------------------------------------

    addParameter(
        "power_supply_status_iff",
        "psc_48v_mon_sts",
        "Voltage",
        "V",
        true, 47.0, 49.0, 48.0,
        true, 44.0, 52.0,
        false,
        "undervoltage",
        "overvoltage"
    );

    addParameter(
        "power_supply_status_iff",
        "psc_48v_curr_sts",
        "Current",
        "A",
        true, 0.3, 0.6, 0.5,
        true, 0.15, 0.8,
        false,
        "undercurrent",
        "overcurrent"
    );

    // --------------------------------------------------------
    // -48V
    // --------------------------------------------------------

    addParameter(
        "power_supply_status_iff",
        "psc_minus_48v_mon_sts",
        "Voltage",
        "V",
        true, -48.5, -47.5, -48.0,
        true, -51.5, -44.5,
        true,
        "overvoltage",
        "undervoltage"
    );

    addParameter(
        "power_supply_status_iff",
        "psc_minus_48v_curr_sts",
        "Current",
        "A",
        true, 0.3, 0.6, 0.5,
        true, 0.15, 0.8,
        false,
        "undercurrent",
        "overcurrent"
    );

    // --------------------------------------------------------
    // +5V
    // --------------------------------------------------------

    addParameter(
        "power_supply_status_iff",
        "psc_5v_mon_sts",
        "Voltage",
        "V",
        true, 4.5, 5.5, 5.0,
        true, 4.0, 6.0,
        false,
        "undervoltage",
        "overvoltage"
    );

    addParameter(
        "power_supply_status_iff",
        "psc_5v_curr_sts",
        "Current",
        "A",
        true, 8.0, 18.0, 12.0,
        true, 4.0, 22.0,
        false,
        "undercurrent",
        "overcurrent"
    );


    // ========================================================
    // C. WGM HEALTH STATUS
    // Total: 1 parameter
    // ========================================================

    addParameter(
        "wgm_health_status",
        "fpga_junction_temperature",
        "Temperature",
        "C",
        true, 0.0, 55.0, 40.0,
        true, -10.0, 70.0,
        false,
        "undertemperature",
        "overtemperature"
    );


    // ========================================================
    // D. SP HEALTH STATUS
    // Total: 1 parameter
    // ========================================================

    addParameter(
        "sp_health_status",
        "fpga_junction_temperature",
        "Temperature",
        "C",
        true, 0.0, 85.0, 45.0,
        true, -20.0, 100.0,
        false,
        "undertemperature",
        "overtemperature"
    );


    // ========================================================
    // E. TRMC HEALTH STATUS
    // Total: 2 parameters
    // ========================================================

    addParameter(
        "trmc_health_status",
        "trmc_temperature",
        "Temperature",
        "C",
        true, -10.0, 50.0, 25.0,
        true, -30.0, 60.0,
        false,
        "undertemperature",
        "overtemperature"
    );

    addParameter(
        "trmc_health_status",
        "humidity",
        "Relative Humidity",
        "%RH",
        true, 20.0, 75.0, 50.0,
        true, 10.0, 90.0,
        false,
        "underhumidity",
        "overhumidity"
    );

    qDebug() << "CMS Parameter Registry initialized.";
    qDebug() << "Total registered parameters:"
             << parameterCount();
}


// ============================================================
// 3. LOAD THRESHOLDS FROM JSON
// ============================================================

bool CMSParameterRegistry::loadThresholdsFromJson(
        const QString &filePath)
{
    QFile file(filePath);

    if (!file.open(QIODevice::ReadOnly))
    {
        qWarning() << "Unable to open threshold JSON:"
                   << filePath;

        return false;
    }

    QJsonParseError parseError;

    const QJsonDocument document =
            QJsonDocument::fromJson(
                file.readAll(),
                &parseError
            );

    file.close();

    if (parseError.error != QJsonParseError::NoError ||
        !document.isObject())
    {
        qWarning() << "Invalid threshold JSON:"
                   << parseError.errorString();

        return false;
    }

    const QJsonObject root = document.object();

    // Work on a copy so an invalid configuration
    // does not partially modify the registry.

    QMap<QString, CMSParameterInfo> updatedParameters =
            parameters;

    // --------------------------------------------------------
    // UPDATE ONE REGISTERED PARAMETER
    // --------------------------------------------------------

    auto updateParameter =
        [&updatedParameters](
            const QString &moduleName,
            const QString &parameterName,
            const QJsonObject &parameterObject) -> bool
    {
        const QString key =
                moduleName + "." + parameterName;

        // Ignore parameters not used by the model.

        if (!updatedParameters.contains(key))
        {
            return true;
        }

        CMSParameterInfo info =
                updatedParameters.value(key);

        if (!applyJsonSpec(info, parameterObject))
        {
            qWarning() << "Invalid threshold configuration:"
                       << key;

            return false;
        }

        updatedParameters.insert(key, info);

        return true;
    };

    // --------------------------------------------------------
    // UPDATE A MODULE OBJECT
    // --------------------------------------------------------

    auto updateModule =
        [&updateParameter](
            const QString &moduleName,
            const QJsonObject &moduleObject) -> bool
    {
        for (auto it = moduleObject.constBegin();
             it != moduleObject.constEnd();
             ++it)
        {
            if (!it.value().isObject())
            {
                continue;
            }

            if (!updateParameter(
                    moduleName,
                    it.key(),
                    it.value().toObject()))
            {
                return false;
            }
        }

        return true;
    };

    // --------------------------------------------------------
    // UPDATE IFF CONFIGURATION
    // --------------------------------------------------------

    auto updateIff =
        [&updateModule, &updateParameter](
            const QJsonValue &iffValue) -> bool
    {
        const QString moduleName =
                "power_supply_status_iff";

        // Object format.

        if (iffValue.isObject())
        {
            return updateModule(
                        moduleName,
                        iffValue.toObject()
                    );
        }

        // Array format.

        if (iffValue.isArray())
        {
            const QJsonArray array =
                    iffValue.toArray();

            for (const QJsonValue &itemValue : array)
            {
                if (!itemValue.isObject())
                {
                    continue;
                }

                const QJsonObject item =
                        itemValue.toObject();

                const QString parameterName =
                        item.value("parameter_id")
                        .toString();

                if (!updateParameter(
                        moduleName,
                        parameterName,
                        item))
                {
                    return false;
                }
            }

            return true;
        }

        return false;
    };

    // --------------------------------------------------------
    // WGM HEALTH STATUS
    // --------------------------------------------------------

    if (root.contains("wgm_health_status"))
    {
        if (!root.value("wgm_health_status").isObject())
        {
            return false;
        }

        if (!updateModule(
                "wgm_health_status",
                root.value(
                    "wgm_health_status").toObject()))
        {
            return false;
        }
    }

    // --------------------------------------------------------
    // PSU HEALTH STATUS
    // --------------------------------------------------------

    if (root.contains("psu_health_status"))
    {
        if (!root.value("psu_health_status").isObject())
        {
            return false;
        }

        if (!updateModule(
                "psu_health_status",
                root.value(
                    "psu_health_status").toObject()))
        {
            return false;
        }
    }

    // --------------------------------------------------------
    // SP HEALTH STATUS
    // --------------------------------------------------------

    if (root.contains("sp_health_status"))
    {
        if (!root.value("sp_health_status").isObject())
        {
            return false;
        }

        if (!updateModule(
                "sp_health_status",
                root.value(
                    "sp_health_status").toObject()))
        {
            return false;
        }
    }

    // --------------------------------------------------------
    // TRMC HEALTH STATUS
    // --------------------------------------------------------

    if (root.contains("trmc_health_status"))
    {
        if (!root.value("trmc_health_status").isObject())
        {
            return false;
        }

        const QJsonObject trmcObject =
                root.value(
                    "trmc_health_status").toObject();

        if (trmcObject.contains("TRMC_temp_humidity"))
        {
            if (!trmcObject.value(
                    "TRMC_temp_humidity").isObject())
            {
                return false;
            }

            if (!updateModule(
                    "trmc_health_status",
                    trmcObject.value(
                        "TRMC_temp_humidity").toObject()))
            {
                return false;
            }
        }
        else
        {
            if (!updateModule(
                    "trmc_health_status",
                    trmcObject))
            {
                return false;
            }
        }

        // Nested IFF power supply configuration.

        if (trmcObject.contains(
                "power_supply_status_iff"))
        {
            if (!updateIff(
                    trmcObject.value(
                        "power_supply_status_iff")))
            {
                return false;
            }
        }
    }

    // --------------------------------------------------------
    // TOP-LEVEL IFF CONFIGURATION
    // --------------------------------------------------------

    if (root.contains("power_supply_status_iff"))
    {
        if (!updateIff(
                root.value("power_supply_status_iff")))
        {
            return false;
        }
    }

    // --------------------------------------------------------
    // COMMIT SUCCESSFULLY VALIDATED CONFIGURATION
    // --------------------------------------------------------

    parameters = updatedParameters;

    qDebug() << "Threshold JSON loaded successfully:"
             << filePath;

    qDebug() << "Registered parameters:"
             << parameterCount();

    return true;
}


// ============================================================
// 4. ADD PARAMETER
// ============================================================

void CMSParameterRegistry::addParameter(
        const QString &moduleName,
        const QString &parameterName,
        const QString &physicalQuantity,
        const QString &unit,
        bool hasRange,
        double minimum,
        double maximum,
        double nominal,
        bool hasFaultThresholds,
        double faultMin,
        double faultMax,
        bool isNegativePolarity,
        const QString &lowFaultName,
        const QString &highFaultName)
{
    CMSParameterInfo info;

    info.moduleName = moduleName;
    info.parameterName = parameterName;

    info.physicalQuantity = physicalQuantity;
    info.unit = unit;

    info.hasRange = hasRange;

    info.minimum = minimum;
    info.maximum = maximum;
    info.nominal = nominal;

    info.hasFaultThresholds = hasFaultThresholds;

    info.faultMin = faultMin;
    info.faultMax = faultMax;

    info.isNegativePolarity = isNegativePolarity;

    info.lowFaultName = lowFaultName;
    info.highFaultName = highFaultName;

    const QString key =
            moduleName + "." + parameterName;

    parameters.insert(key, info);
}


// ============================================================
// 5. CHECK PARAMETER REGISTRATION
// ============================================================

bool CMSParameterRegistry::contains(
        const QString &moduleName,
        const QString &parameterName) const
{
    const QString key =
            moduleName + "." + parameterName;

    return parameters.contains(key);
}


// ============================================================
// 6. GET PARAMETER INFORMATION
// ============================================================

CMSParameterInfo CMSParameterRegistry::getParameterInfo(
        const QString &moduleName,
        const QString &parameterName) const
{
    const QString key =
            moduleName + "." + parameterName;

    return parameters.value(key);
}


// ============================================================
// 7. GET ALL REGISTERED PARAMETERS
// ============================================================

QList<CMSParameterInfo>
CMSParameterRegistry::getAllParameters() const
{
    return parameters.values();
}


// ============================================================
// 8. GET NUMBER OF REGISTERED PARAMETERS
// ============================================================

int CMSParameterRegistry::parameterCount() const
{
    return parameters.size();
}

// =============================================================
// MERGED SOURCE: cmsparameterstate.cpp
// Original logic retained unchanged below
// =============================================================

#include <QDebug>
#include <cmath>

// ============================================================
// 1. CONSTRUCTOR
// ============================================================

CMSParameterState::CMSParameterState()
{
}


// ============================================================
// 2. CREATE UNIQUE PARAMETER KEY
// ============================================================

// Key format:
// moduleName.parameterName
//
// Example:
// psu_health_status.rdp_voltage

QString CMSParameterState::makeKey(
        const QString &moduleName,
        const QString &parameterName) const
{
    return moduleName + "." + parameterName;
}


// ============================================================
// 3. VALIDATE INCOMING PARAMETER VALUES
// ============================================================

bool CMSParameterState::validateUpdate(
        const QString &moduleName,
        const QMap<QString, double> &newValues) const
{
    // --------------------------------------------------------
// CHECK 1: INPUT MUST NOT BE EMPTY
    // --------------------------------------------------------

    if (newValues.isEmpty())
    {
        qWarning() << "No parameters received.";
        return false;
    }

    // --------------------------------------------------------
    // CHECK 2: PARAMETER MUST BE REGISTERED
    // CHECK 3: VALUE MUST BE FINITE
    // --------------------------------------------------------

    for (auto it = newValues.constBegin();
         it != newValues.constEnd();
         ++it)
    {
        const QString parameterName = it.key();
        const double value = it.value();

        if (!registry.contains(moduleName, parameterName))
        {
            qWarning() << "Unsupported parameter:"
                       << moduleName
                       << parameterName;

            return false;
        }

        // Reject NaN and infinity.
        // Do not reject values outside normal ranges,
        // since fault injection requires such values.

        if (!std::isfinite(value))
        {
            qWarning() << "Invalid numeric value:"
                       << moduleName
                       << parameterName
                       << value;

            return false;
        }
    }

    return true;
}


// ============================================================
// 4. UPDATE A SINGLE PARAMETER
// ============================================================

bool CMSParameterState::updateParameter(
        const QString &moduleName,
        const QString &parameterName,
        double newValue)
{
    QMap<QString, double> values;

    values.insert(parameterName, newValue);

    // The parameter is considered changed only
    // if its value differs from the stored input.

    return updateParameters(moduleName, values);
}


// ============================================================
// 5. UPDATE MULTIPLE PARAMETERS
// AUTOMATIC CHANGE DETECTION
// ============================================================

bool CMSParameterState::updateParameters(
        const QString &moduleName,
        const QMap<QString, double> &newValues)
{
    // Validate before comparing the values.

    if (!validateUpdate(moduleName, newValues))
    {
        return false;
    }

    QStringList editedParameters;

    // Compare each incoming value against
    // the last stored input value.

    for (auto it = newValues.constBegin();
         it != newValues.constEnd();
         ++it)
    {
        const QString key =
                makeKey(moduleName, it.key());

        const double newValue = it.value();

        // First-time input is treated as changed.

        if (!currentInputs.contains(key))
        {
            editedParameters.append(it.key());
            continue;
        }

        const double previousValue =
                currentInputs.value(key);

        if (previousValue != newValue)
        {
            editedParameters.append(it.key());
        }
    }

    // Apply the update using the detected changes.

    return updateParameters(
                moduleName,
                newValues,
                editedParameters);
}


// ============================================================
// 6. UPDATE WITH EXPLICIT CHANGE INFORMATION
// ============================================================

bool CMSParameterState::updateParameters(
        const QString &moduleName,
        const QMap<QString, double> &newValues,
        const QStringList &editedParameters)
{
    // --------------------------------------------------------
    // STEP 1: VALIDATE RECEIVED VALUES
    // --------------------------------------------------------

    if (!validateUpdate(moduleName, newValues))
    {
        return false;
    }

    // --------------------------------------------------------
    // STEP 2: VALIDATE EDITED PARAMETER LIST
    // --------------------------------------------------------

    // Every edited parameter must exist
    // in the incoming update.

    for (const QString &parameterName : editedParameters)
    {
        if (!newValues.contains(parameterName))
        {
            qWarning() << "Edited parameter not supplied:"
                       << moduleName
                       << parameterName;

            return false;
        }
    }

    // --------------------------------------------------------
    // STEP 3: PRESERVE PREVIOUS VALUES
    // --------------------------------------------------------

    // Save values before applying the update.

    previousInputs = currentInputs;

    // --------------------------------------------------------
    // STEP 4: CLEAR PREVIOUS UPDATE FLAGS
    // --------------------------------------------------------

    receivedParameters.clear();
    changedParameters.clear();

    // --------------------------------------------------------
    // STEP 5: STORE NEW INPUT VALUES
    // --------------------------------------------------------

    for (auto it = newValues.constBegin();
         it != newValues.constEnd();
         ++it)
    {
        const QString parameterName = it.key();

        const QString key =
                makeKey(moduleName, parameterName);

        const double newValue = it.value();

        // Record that this parameter was received.

        receivedParameters.append(parameterName);

        // Store latest frontend/fault-injected value.

        currentInputs.insert(key, newValue);

        // Record parameters explicitly edited.

        if (editedParameters.contains(parameterName))
        {
            changedParameters.append(parameterName);

            qDebug() << "Changed parameter:"
                     << key
                     << "Value:" << newValue;
        }
        else
        {
            qDebug() << "Received unchanged parameter:"
                     << key
                     << "Value:" << newValue;
        }
    }

    return true;
}


// ============================================================
// 7. CHECK IF PARAMETER VALUE EXISTS
// ============================================================

bool CMSParameterState::hasValue(
        const QString &moduleName,
        const QString &parameterName) const
{
    return currentInputs.contains(
                makeKey(moduleName, parameterName));
}


// ============================================================
// 8. GET ONE PARAMETER VALUE
// ============================================================

double CMSParameterState::getValue(
        const QString &moduleName,
        const QString &parameterName) const
{
    return currentInputs.value(
                makeKey(moduleName, parameterName),
                0.0);
}


// ============================================================
// 9. GET ALL VALUES OF A MODULE
// ============================================================

QMap<QString, double>
CMSParameterState::getModuleValues(
        const QString &moduleName) const
{
    QMap<QString, double> result;

    const QString prefix = moduleName + ".";

    for (auto it = currentInputs.constBegin();
         it != currentInputs.constEnd();
         ++it)
    {
        if (it.key().startsWith(prefix))
        {
            const QString parameterName =
                    it.key().mid(prefix.length());

            result.insert(
                        parameterName,
                        it.value());
        }
    }

    return result;
}


// ============================================================
// 10. GET CHANGED PARAMETERS
// ============================================================

QStringList CMSParameterState::getChangedParameters() const
{
    return changedParameters;
}


// ============================================================
// 11. GET RECEIVED PARAMETERS
// ============================================================

QStringList CMSParameterState::getReceivedParameters() const
{
    return receivedParameters;
}


// ============================================================
// 12. GET STORED PARAMETER COUNT
// ============================================================

int CMSParameterState::storedParameterCount() const
{
    return currentInputs.size();
}


// ============================================================
// 13. LOAD THRESHOLDS FROM JSON
// ============================================================

bool CMSParameterState::loadThresholdsFromJson(
        const QString &filePath)
{
    return registry.loadThresholdsFromJson(filePath);
}


// ============================================================
// 14. GET PARAMETER REGISTRY
// ============================================================

const CMSParameterRegistry &
CMSParameterState::getRegistry() const
{
    return registry;
}

// =============================================================
// MERGED SOURCE: cmscalculatedstate.cpp
// Original logic retained unchanged below
// =============================================================

#include <cmath>

// --------------------------------
// CONSTRUCTOR
// --------------------------------

CMSCalculatedState::CMSCalculatedState()
{
}


// --------------------------------
// CREATE UNIQUE PARAMETER KEY
// --------------------------------

QString CMSCalculatedState::makeKey(
        const QString &moduleName,
        const QString &parameterName) const
{
    return moduleName + "." + parameterName;
}


// --------------------------------
// STORE ONE CALCULATED VALUE
// --------------------------------

bool CMSCalculatedState::setValue(
        const QString &moduleName,
        const QString &parameterName,
        double value)
{
    // Reject invalid numeric values.
    if (!std::isfinite(value))
    {
        return false;
    }

    const QString key =
        makeKey(moduleName, parameterName);

    calculatedValues.insert(key, value);

    return true;
}


// --------------------------------
// STORE VOLTAGE AND CURRENT TOGETHER
// --------------------------------

bool CMSCalculatedState::setElectricalValues(
        const QString &moduleName,
        const QString &voltageName,
        const QString &currentName,
        double voltage,
        double current)
{
    // Validate both values before storing.
    if (!std::isfinite(voltage) ||
        !std::isfinite(current))
    {
        return false;
    }

    calculatedValues.insert(
        makeKey(moduleName, voltageName),
        voltage
    );

    calculatedValues.insert(
        makeKey(moduleName, currentName),
        current
    );

    return true;
}


// --------------------------------
// CHECK IF CALCULATED VALUE EXISTS
// --------------------------------

bool CMSCalculatedState::hasValue(
        const QString &moduleName,
        const QString &parameterName) const
{
    return calculatedValues.contains(
        makeKey(moduleName, parameterName)
    );
}


// --------------------------------
// GET ONE CALCULATED VALUE
// --------------------------------

double CMSCalculatedState::getValue(
        const QString &moduleName,
        const QString &parameterName) const
{
    return calculatedValues.value(
        makeKey(moduleName, parameterName),
        0.0
    );
}


// --------------------------------
// GET ALL VALUES FOR ONE MODULE
// --------------------------------

QMap<QString, double> CMSCalculatedState::getModuleValues(
        const QString &moduleName) const
{
    QMap<QString, double> result;

    const QString prefix = moduleName + ".";

    for (auto it = calculatedValues.constBegin();
         it != calculatedValues.constEnd();
         ++it)
    {
        if (it.key().startsWith(prefix))
        {
            const QString parameterName =
                it.key().mid(prefix.length());

            result.insert(
                parameterName,
                it.value()
            );
        }
    }

    return result;
}

