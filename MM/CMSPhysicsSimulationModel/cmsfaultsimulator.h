
#ifndef CMSFAULTSIMULATOR_H
#define CMSFAULTSIMULATOR_H

#include <QString>
#include <QList>

#include "cmsparameterdata.h"

// ============================================================
// 1. PARAMETER HEALTH STATES
// ============================================================

enum class CMSHealthState
{
    Normal = 0,
    Degraded = 1,
    Faulty = 2
};

QString healthStateToString(CMSHealthState state);

// ============================================================
// 2. PARAMETER FAULT STATUS
// ============================================================

struct CMSParameterFaultStatus
{
    QString moduleName;
    QString parameterName;

    double value;
    QString unit;

    CMSHealthState state;
    QString faultType;

    double operatingMin;
    double operatingMax;

    double faultMin;
    double faultMax;

    QString message;

    CMSParameterFaultStatus()
        : value(0.0),
          state(CMSHealthState::Normal),
          faultType("normal"),
          operatingMin(0.0),
          operatingMax(0.0),
          faultMin(0.0),
          faultMax(0.0)
    {
    }
};

// ============================================================
// 3. SCHEDULED FAULT CONFIGURATION
// ============================================================

struct CMSScheduledFault
{
    QString moduleName;
    QString parameterName;

    double targetValue;
    double triggerTimeSeconds;

    bool triggered;
    QString description;

    // True: gradual progression
    // False: immediate fault
    bool gradual;

    double startValue;
    double startTimeSeconds;

    double faultBoundaryValue;
    QString direction;

    CMSScheduledFault()
        : targetValue(0.0),
          triggerTimeSeconds(0.0),
          triggered(false),
          gradual(false),
          startValue(0.0),
          startTimeSeconds(0.0),
          faultBoundaryValue(0.0)
    {
    }
};

// ============================================================
// 4. CMS FAULT SIMULATOR
// ============================================================

class CMSFaultSimulator
{
public:
    CMSFaultSimulator();

    // Evaluate one parameter's health.
    CMSParameterFaultStatus evaluateParameter(
        const CMSParameterInfo &info,
        double value
    ) const;

    // Evaluate all registered parameters.
    QList<CMSParameterFaultStatus> evaluateAll(
        const CMSParameterRegistry &registry,
        const CMSCalculatedState &calculatedState
    ) const;

    // Evaluate parameters belonging to one module.
    QList<CMSParameterFaultStatus> evaluateModule(
        const QString &moduleName,
        const CMSParameterRegistry &registry,
        const CMSCalculatedState &calculatedState
    ) const;

    // Determine worst health in one module.
    CMSHealthState getModuleHealthState(
        const QString &moduleName,
        const CMSParameterRegistry &registry,
        const CMSCalculatedState &calculatedState
    ) const;

    // Determine overall health.
    CMSHealthState getSystemHealthState(
        const CMSParameterRegistry &registry,
        const CMSCalculatedState &calculatedState
    ) const;

    // ========================================================
    // IMMEDIATE FAULT
    // ========================================================

    bool scheduleFault(
        const QString &moduleName,
        const QString &parameterName,
        double targetValue,
        double delaySeconds,
        const CMSParameterRegistry &registry,
        const QString &description = QString()
    );

    // ========================================================
    // GRADUAL FAULT
    // ========================================================

    // Direction:
    // OVER  - increase magnitude toward upper fault region
    // UNDER - decrease magnitude toward lower fault region
    //
    // Supports negative-polarity IFF voltage rails.

    bool scheduleProgressiveFault(
        const QString &moduleName,
        const QString &parameterName,
        const QString &direction,
        double faultAfterSeconds,
        double startValue,
        const CMSParameterRegistry &registry,
        double marginFraction = 0.1
    );

    // Calculate gradual fault values at simulation time.
    QList<CMSScheduledFault> progressiveFaultsAt(
        double timeSeconds
    ) const;

    // ========================================================
    // FAULT MANAGEMENT
    // ========================================================

    bool hasPendingFaultBefore(
        double endTimeSeconds,
        double &nextTriggerTime
    ) const;

    QList<CMSScheduledFault> popDueFaults(
        double currentTimeSeconds
    );

    // NEW:
    // Cancel faults for one particular parameter.
    // Other parameters' faults remain scheduled.
    void cancelFault(
        const QString &moduleName,
        const QString &parameterName
    );

    // Remove all fault schedules.
    void clearScheduledFaults();

    // Reset the simulation clock.
    void resetSimulationTime();

    double getSimulationTime() const;

    void setSimulationTime(
        double timeSeconds
    );

    QList<CMSScheduledFault> getScheduledFaults() const;

private:
    double simulationTimeSeconds;

    QList<CMSScheduledFault> scheduledFaults;
};

#endif // CMSFAULTSIMULATOR_H
