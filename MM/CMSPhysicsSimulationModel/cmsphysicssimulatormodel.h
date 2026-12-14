
#ifndef CMSPHYSICSSIMULATORMODEL_H
#define CMSPHYSICSSIMULATORMODEL_H

#include <QString>
#include <QStringList>
#include <QMap>
#include <QList>

#include "cmsparameterdata.h"
#include "cmsphysics.h"
#include "cmsenvironmentalphysics.h"
#include "cmsfaultsimulator.h"

// ============================================================
// CMS PHYSICS SIMULATOR MODEL
// ============================================================

class CMSPhysicsSimulatorModel
{
public:

    // --------------------------------------------------------
    // 1. CONSTRUCTOR
    // --------------------------------------------------------

    CMSPhysicsSimulatorModel();

    // --------------------------------------------------------
    // 2. LOAD PARAMETER THRESHOLDS
    // --------------------------------------------------------

    bool loadThresholdsFromJson(
        const QString &filePath
    );

    // --------------------------------------------------------
    // 3. INITIALIZE NOMINAL VALUES
    // --------------------------------------------------------

    // Initialize registered parameters using their
    // nominal values from cmsparameter_threshold.json.

    bool initializeNominalValues();

    // --------------------------------------------------------
    // 4. UPDATE PARAMETER VALUES
    // --------------------------------------------------------

    // Automatically detect which values changed.

    bool updateModule(
        const QString &moduleName,
        const QMap<QString, double> &values
    );

    // Explicitly specify edited parameters.
    // This allows voltage-driven and current-driven
    // physics calculations to work correctly.

    bool updateModule(
        const QString &moduleName,
        const QMap<QString, double> &values,
        const QStringList &editedParameters
    );

    // --------------------------------------------------------
    // 5. ADVANCE SIMULATION TIME
    // --------------------------------------------------------

    // Advance physics calculations by elapsedSeconds.
    //
    // This includes:
    // - Electrical calculations
    // - Thermal calculations
    // - Cross-module temperature relationships
    // - Gradual fault progression
    // - Scheduled fault triggering

    bool advanceTime(
        double elapsedSeconds
    );

    // --------------------------------------------------------
    // 6. SCHEDULE IMMEDIATE FAULT
    // --------------------------------------------------------

    bool scheduleFault(
        const QString &moduleName,
        const QString &parameterName,
        double targetValue,
        double delaySeconds,
        const QString &description = QString()
    );

    // --------------------------------------------------------
    // 7. SCHEDULE GRADUAL FAULT
    // --------------------------------------------------------

    // Automatically calculate a faulty target
    // from the configured fault thresholds.
    //
    // OVER  : Increase parameter magnitude
    // UNDER : Decrease parameter magnitude
    //
    // Negative-voltage IFF rails are handled
    // according to their configured polarity.
    //
    // Fault progression is linear with time.

    bool scheduleProgressiveFault(
        const QString &moduleName,
        const QString &parameterName,
        const QString &direction,
        double faultAfterSeconds,
        double marginFraction = 0.1
    );

    // --------------------------------------------------------
    // 8. APPLY FRONTEND FAULT COMMAND
    // --------------------------------------------------------

    // NEW FUNCTION
    //
    // Supported directions:
    //
    // OVER:
    //     Schedule a gradual fault in the upper
    //     magnitude direction.
    //
    // UNDER:
    //     Schedule a gradual fault in the lower
    //     magnitude direction.
    //
    // OPTIMAL:
    //     Cancel the selected parameter's fault
    //     and restore its nominal value.
    //
    // A new valid command replaces any existing
    // scheduled fault for the same parameter.
    //
    // Other parameters' schedules remain unchanged.

    bool applyFaultCommand(
        const QString &moduleName,
        const QString &parameterName,
        const QString &direction,
        double faultAfterSeconds = 0.0
    );

    // --------------------------------------------------------
    // 9. MANAGE SCHEDULED FAULTS
    // --------------------------------------------------------

    void clearScheduledFaults();

    QList<CMSScheduledFault> getScheduledFaults() const;

    // --------------------------------------------------------
    // 10. GET SIMULATION TIME
    // --------------------------------------------------------

    double getSimulationTime() const;

    // --------------------------------------------------------
    // 11. EVALUATE ONE PARAMETER
    // --------------------------------------------------------

    bool evaluateParameterFault(
        const QString &moduleName,
        const QString &parameterName,
        CMSParameterFaultStatus &status
    ) const;

    // --------------------------------------------------------
    // 12. EVALUATE ONE MODULE
    // --------------------------------------------------------

    QList<CMSParameterFaultStatus> evaluateModuleFaults(
        const QString &moduleName
    ) const;

    // --------------------------------------------------------
    // 13. EVALUATE ALL REGISTERED PARAMETERS
    // --------------------------------------------------------

    QList<CMSParameterFaultStatus> evaluateAllFaults() const;

    // --------------------------------------------------------
    // 14. GET MODULE HEALTH
    // --------------------------------------------------------

    CMSHealthState getModuleHealthState(
        const QString &moduleName
    ) const;

    // --------------------------------------------------------
    // 15. GET SYSTEM HEALTH
    // --------------------------------------------------------

    CMSHealthState getSystemHealthState() const;

    // --------------------------------------------------------
    // 16. ACCESS PARAMETER REGISTRY
    // --------------------------------------------------------

    const CMSParameterRegistry &getRegistry() const;

    // --------------------------------------------------------
    // 17. GET ONE CALCULATED PARAMETER
    // --------------------------------------------------------

    bool getCalculatedValue(
        const QString &moduleName,
        const QString &parameterName,
        double &value
    ) const;

    // --------------------------------------------------------
    // 18. GET ALL CALCULATED VALUES FOR A MODULE
    // --------------------------------------------------------

    QMap<QString, double> getCalculatedModule(
        const QString &moduleName
    ) const;

    // --------------------------------------------------------
    // 19. GET ALL INPUT VALUES FOR A MODULE
    // --------------------------------------------------------

    QMap<QString, double> getInputModule(
        const QString &moduleName
    ) const;

private:

    // ========================================================
    // INTERNAL MODEL COMPONENTS
    // ========================================================

    // Stores received parameter values and ranges.
    CMSParameterState inputState;

    // Stores calculated physics results.
    CMSCalculatedState calculatedState;

    // Handles electrical and electrothermal physics.
    CMSChannelProcessor channelProcessor;

    // Handles temperature and humidity relationships.
    CMSEnvironmentalPhysics environmentalPhysics;

    // Handles fault classification and scheduling.
    CMSFaultSimulator faultSimulator;

    // ========================================================
    // INTERNAL PROCESSING FUNCTIONS
    // ========================================================

    // --------------------------------------------------------
    // 20. PROCESS TRMC ENVIRONMENT
    // --------------------------------------------------------

    bool processTrmcEnvironment();

    // --------------------------------------------------------
    // 21. PROCESS A TEMPERATURE PARAMETER
    // --------------------------------------------------------

    bool processTemperatureParameter(
        const QString &moduleName,
        const QString &parameterName
    );

    // --------------------------------------------------------
    // 22. UPDATE CROSS-MODULE TEMPERATURES
    // --------------------------------------------------------

    bool updateCoupledSubsystemTemperatures(
        double elapsedSeconds
    );

    // --------------------------------------------------------
    // 23. APPLY ONE FAULT VALUE
    // --------------------------------------------------------

    bool applyFaultValue(
        const CMSScheduledFault &fault
    );

    // --------------------------------------------------------
    // 24. APPLY GRADUAL FAULT VALUES
    // --------------------------------------------------------

    bool applyProgressiveFaults(
        double timeSeconds
    );
};

#endif // CMSPHYSICSSIMULATORMODEL_H
