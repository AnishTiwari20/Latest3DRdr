#ifndef CMSPARAMETERDATA_H
#define CMSPARAMETERDATA_H

// Combined header for parameter registration, received input state,
// and calculated physics state.
// Original class declarations are preserved unchanged.

#include <QString>
#include <QStringList>
#include <QMap>
#include <QList>

// ============================================================
// Original declarations from cmsparameterregistry.h
// ============================================================
// ============================================================
// 1. CMS PARAMETER INFORMATION
// ============================================================

struct CMSParameterInfo
{
    // --------------------------------------------------------
    // PARAMETER IDENTIFICATION
    // --------------------------------------------------------

    QString moduleName;
    QString parameterName;

    // Physical quantity:
    // Voltage, Current, Temperature, Humidity, etc.
    QString physicalQuantity;

    // Measurement unit:
    // V, A, C, %RH, etc.
    QString unit;

    // --------------------------------------------------------
    // NORMAL OPERATING RANGE
    // --------------------------------------------------------

    bool hasRange;

    double minimum;
    double maximum;

    // Initial/default operating value.
    double nominal;

    // --------------------------------------------------------
    // FAULT THRESHOLDS
    // --------------------------------------------------------

    bool hasFaultThresholds;

    double faultMin;
    double faultMax;

    // --------------------------------------------------------
    // ELECTRICAL POLARITY
    // --------------------------------------------------------

    // True for negative-voltage IFF power rails,
    // such as -12V and -48V.
    bool isNegativePolarity;

    // --------------------------------------------------------
    // FAULT DESCRIPTIONS
    // --------------------------------------------------------

    QString lowFaultName;
    QString highFaultName;

    // --------------------------------------------------------
    // DEFAULT CONSTRUCTOR
    // --------------------------------------------------------

    CMSParameterInfo()
        : hasRange(false),
          minimum(0.0),
          maximum(0.0),
          nominal(0.0),
          hasFaultThresholds(false),
          faultMin(0.0),
          faultMax(0.0),
          isNegativePolarity(false)
    {
    }
};


// ============================================================
// 2. CMS PARAMETER REGISTRY CLASS
// ============================================================

class CMSParameterRegistry
{
public:

    // --------------------------------------------------------
    // CONSTRUCTOR
    // --------------------------------------------------------

    CMSParameterRegistry();

    // --------------------------------------------------------
    // 1. LOAD PARAMETER THRESHOLDS FROM JSON
    // --------------------------------------------------------

    // Read nominal values, operating ranges
    // and fault thresholds from a JSON file.
    //
    // File:
    // cmsparameter_threshold.json
    //
    // Only already registered parameters
    // will be updated.

    bool loadThresholdsFromJson(
        const QString &filePath
    );

    // --------------------------------------------------------
    // 2. CHECK WHETHER PARAMETER EXISTS
    // --------------------------------------------------------

    // Returns true when the specified parameter
    // is registered in the physics model.

    bool contains(
        const QString &moduleName,
        const QString &parameterName
    ) const;

    // --------------------------------------------------------
    // 3. GET INFORMATION FOR ONE PARAMETER
    // --------------------------------------------------------

    // Returns complete parameter information,
    // including nominal and threshold values.
    //
    // Call contains() first when a valid
    // registered parameter is required.

    CMSParameterInfo getParameterInfo(
        const QString &moduleName,
        const QString &parameterName
    ) const;

    // --------------------------------------------------------
    // 4. GET ALL REGISTERED PARAMETERS
    // --------------------------------------------------------

    QList<CMSParameterInfo> getAllParameters() const;

    // --------------------------------------------------------
    // 5. GET NUMBER OF REGISTERED PARAMETERS
    // --------------------------------------------------------

    int parameterCount() const;

private:

    // --------------------------------------------------------
    // 6. PARAMETER STORAGE
    // --------------------------------------------------------

    // Each parameter is identified using:
    //
    // moduleName.parameterName
    //
    // Example:
    // psu_health_status.rdp_voltage

    QMap<QString, CMSParameterInfo> parameters;

    // --------------------------------------------------------
    // 7. REGISTER A PARAMETER
    // --------------------------------------------------------

    // Add a numerical parameter with its
    // initial operating and fault limits.
    //
    // Used by the registry constructor.

    void addParameter(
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
        const QString &highFaultName
    );
};


// ============================================================
// Original declarations from cmsparameterstate.h
// ============================================================
// ============================================================
// CMS PARAMETER STATE CLASS
// ============================================================

class CMSParameterState
{
public:

    // --------------------------------------------------------
    // 1. CONSTRUCTOR
    // --------------------------------------------------------

    CMSParameterState();

    // --------------------------------------------------------
    // 2. UPDATE ONE PARAMETER
    // --------------------------------------------------------

    // Update a single registered parameter.
    //
    // Example:
    // updateParameter(
    //     "psu_health_status",
    //     "rdp_voltage",
    //     5.5
    // );

    bool updateParameter(
        const QString &moduleName,
        const QString &parameterName,
        double newValue
    );

    // --------------------------------------------------------
    // 3. UPDATE MULTIPLE PARAMETERS
    // --------------------------------------------------------

    // Automatically detect changed parameters
    // by comparing incoming values with stored inputs.

    bool updateParameters(
        const QString &moduleName,
        const QMap<QString, double> &newValues
    );

    // --------------------------------------------------------
    // 4. UPDATE WITH EXPLICIT CHANGE INFORMATION
    // --------------------------------------------------------

    // Use this method when the caller knows
    // exactly which parameters were edited.
    //
    // This is especially important when the
    // fault simulator injects a value into a
    // specific parameter.
    //
    // newValues:
    //     All supplied values for this update.
    //
    // editedParameters:
    //     Names of parameters explicitly changed.
    //
    // Example:
    // newValues:
    //     rdp_voltage = 5.5
    //     rdp_current = 8.0
    //
    // editedParameters:
    //     rdp_voltage
    //
    // Result:
    //     Voltage is treated as changed.
    //     Current is treated as unchanged.

    bool updateParameters(
        const QString &moduleName,
        const QMap<QString, double> &newValues,
        const QStringList &editedParameters
    );

    // --------------------------------------------------------
    // 5. CHECK WHETHER A PARAMETER HAS A VALUE
    // --------------------------------------------------------

    bool hasValue(
        const QString &moduleName,
        const QString &parameterName
    ) const;

    // --------------------------------------------------------
    // 6. GET ONE PARAMETER VALUE
    // --------------------------------------------------------

    double getValue(
        const QString &moduleName,
        const QString &parameterName
    ) const;

    // --------------------------------------------------------
    // 7. GET ALL STORED VALUES FOR A MODULE
    // --------------------------------------------------------

    QMap<QString, double> getModuleValues(
        const QString &moduleName
    ) const;

    // --------------------------------------------------------
    // 8. GET CHANGED PARAMETERS
    // --------------------------------------------------------

    // Returns parameters explicitly edited
    // in the most recent update.

    QStringList getChangedParameters() const;

    // --------------------------------------------------------
    // 9. GET RECEIVED PARAMETERS
    // --------------------------------------------------------

    // Returns all parameter names supplied
    // in the most recent update.

    QStringList getReceivedParameters() const;

    // --------------------------------------------------------
    // 10. GET STORED PARAMETER COUNT
    // --------------------------------------------------------

    int storedParameterCount() const;

    // --------------------------------------------------------
    // 11. LOAD PARAMETER THRESHOLDS
    // --------------------------------------------------------

    bool loadThresholdsFromJson(
        const QString &filePath
    );

    // --------------------------------------------------------
    // 12. ACCESS PARAMETER REGISTRY
    // --------------------------------------------------------

    const CMSParameterRegistry &getRegistry() const;

private:

    // --------------------------------------------------------
    // 13. PARAMETER REGISTRY
    // --------------------------------------------------------

    CMSParameterRegistry registry;

    // --------------------------------------------------------
    // 14. CURRENT INPUT VALUES
    // --------------------------------------------------------

    // Key format:
    // moduleName.parameterName
    //
    // Example:
    // psu_health_status.rdp_voltage

    QMap<QString, double> currentInputs;

    // --------------------------------------------------------
    // 15. PREVIOUS INPUT VALUES
    // --------------------------------------------------------

    // Snapshot of values before the latest update.

    QMap<QString, double> previousInputs;

    // --------------------------------------------------------
    // 16. PARAMETER CHANGE TRACKING
    // --------------------------------------------------------

    QStringList receivedParameters;
    QStringList changedParameters;

    // --------------------------------------------------------
    // 17. CREATE UNIQUE PARAMETER KEY
    // --------------------------------------------------------

    QString makeKey(
        const QString &moduleName,
        const QString &parameterName
    ) const;

    // --------------------------------------------------------
    // 18. VALIDATE INCOMING PARAMETER VALUES
    // --------------------------------------------------------

    // Checks that:
    //
    // 1. The update is not empty.
    // 2. Every parameter is registered.
    // 3. Every numeric value is finite.
    //
    // Fault values outside the operating range
    // are allowed because this is a simulator.

    bool validateUpdate(
        const QString &moduleName,
        const QMap<QString, double> &newValues
    ) const;
};


// ============================================================
// Original declarations from cmscalculatedstate.h
// ============================================================
class CMSCalculatedState
{
public:
    CMSCalculatedState();

    // Store one calculated parameter value.
    bool setValue(
        const QString &moduleName,
        const QString &parameterName,
        double value
    );

    // Store voltage and current together.
    bool setElectricalValues(
        const QString &moduleName,
        const QString &voltageName,
        const QString &currentName,
        double voltage,
        double current
    );

    // Check whether a calculated parameter exists.
    bool hasValue(
        const QString &moduleName,
        const QString &parameterName
    ) const;

    // Retrieve a calculated parameter value.
    double getValue(
        const QString &moduleName,
        const QString &parameterName
    ) const;

    // Retrieve all calculated values of one module.
    QMap<QString, double> getModuleValues(
        const QString &moduleName
    ) const;

private:
    // Stores values using the key "module.parameter".
    QMap<QString, double> calculatedValues;

    // Create a unique key for a parameter.
    QString makeKey(
        const QString &moduleName,
        const QString &parameterName
    ) const;
};

#endif // CMSPARAMETERDATA_H
