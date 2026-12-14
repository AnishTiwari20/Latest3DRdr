
#include "cmsfaultsimulator.h"

#include <algorithm>
#include <cmath>
#include <limits>

// ============================================================
// 1. CONVERT HEALTH STATE TO STRING
// ============================================================

QString healthStateToString(CMSHealthState state)
{
    switch (state)
    {
    case CMSHealthState::Normal:
        return "normal";

    case CMSHealthState::Degraded:
        return "degraded";

    case CMSHealthState::Faulty:
        return "faulty";
    }

    return "faulty";
}

// ============================================================
// 2. CONSTRUCTOR
// ============================================================

CMSFaultSimulator::CMSFaultSimulator()
    : simulationTimeSeconds(0.0)
{
}

// ============================================================
// 3. EVALUATE ONE PARAMETER
// ============================================================

CMSParameterFaultStatus CMSFaultSimulator::evaluateParameter(
        const CMSParameterInfo &info,
        double value) const
{
    CMSParameterFaultStatus status;

    status.moduleName = info.moduleName;
    status.parameterName = info.parameterName;
    status.value = value;
    status.unit = info.unit;

    status.operatingMin = info.minimum;
    status.operatingMax = info.maximum;
    status.faultMin = info.faultMin;
    status.faultMax = info.faultMax;

    // Invalid numeric value
    if (!std::isfinite(value))
    {
        status.state = CMSHealthState::Faulty;
        status.faultType = "invalid_value";
        status.message = "Invalid numeric parameter value.";
        return status;
    }

    // No operating range
    if (!info.hasRange)
    {
        status.state = CMSHealthState::Normal;
        status.faultType = "no_range";
        status.message =
                "No operating range defined; health not assessed.";
        return status;
    }

    // Normal operating range
    if (value >= info.minimum &&
        value <= info.maximum)
    {
        status.state = CMSHealthState::Normal;
        status.faultType = "normal";
        status.message =
                "Parameter is within normal operating range.";
        return status;
    }

    // Determine fault condition
    const bool belowOperatingRange =
            value < info.minimum;

    QString phenomenon;

    if (belowOperatingRange)
    {
        phenomenon = info.lowFaultName.isEmpty()
                ? "below_operating_min"
                : info.lowFaultName;
    }
    else
    {
        phenomenon = info.highFaultName.isEmpty()
                ? "above_operating_max"
                : info.highFaultName;
    }

    // Special humidity condition
    if (info.moduleName == "trmc_health_status" &&
        info.parameterName == "humidity" &&
        value > 100.0)
    {
        phenomenon = "condensation";
    }

    status.faultType = phenomenon;

    // Degraded range
    if (info.hasFaultThresholds &&
        value >= info.faultMin &&
        value <= info.faultMax)
    {
        status.state = CMSHealthState::Degraded;

        status.message =
                QString("DEGRADED: %1 is outside operating "
                        "range [%2, %3] but within "
                        "fault thresholds [%4, %5].")
                .arg(info.parameterName)
                .arg(info.minimum)
                .arg(info.maximum)
                .arg(info.faultMin)
                .arg(info.faultMax);

        return status;
    }

    // Faulty range
    status.state = CMSHealthState::Faulty;

    status.message =
            QString("FAULTY: %1 has exceeded its "
                    "configured fault threshold.")
            .arg(info.parameterName);

    return status;
}

// ============================================================
// 4. EVALUATE ALL PARAMETERS
// ============================================================

QList<CMSParameterFaultStatus> CMSFaultSimulator::evaluateAll(
        const CMSParameterRegistry &registry,
        const CMSCalculatedState &calculatedState) const
{
    QList<CMSParameterFaultStatus> results;

    const QList<CMSParameterInfo> parameters =
            registry.getAllParameters();

    for (const CMSParameterInfo &info : parameters)
    {
        if (!calculatedState.hasValue(
                info.moduleName,
                info.parameterName))
        {
            continue;
        }

        const double value =
                calculatedState.getValue(
                    info.moduleName,
                    info.parameterName);

        results.append(
            evaluateParameter(info, value)
        );
    }

    return results;
}

// ============================================================
// 5. EVALUATE ONE MODULE
// ============================================================

QList<CMSParameterFaultStatus> CMSFaultSimulator::evaluateModule(
        const QString &moduleName,
        const CMSParameterRegistry &registry,
        const CMSCalculatedState &calculatedState) const
{
    QList<CMSParameterFaultStatus> results;

    const QList<CMSParameterInfo> parameters =
            registry.getAllParameters();

    for (const CMSParameterInfo &info : parameters)
    {
        if (info.moduleName != moduleName)
            continue;

        if (!calculatedState.hasValue(
                info.moduleName,
                info.parameterName))
        {
            continue;
        }

        const double value =
                calculatedState.getValue(
                    info.moduleName,
                    info.parameterName);

        results.append(
            evaluateParameter(info, value)
        );
    }

    return results;
}

// ============================================================
// 6. MODULE HEALTH
// ============================================================

CMSHealthState CMSFaultSimulator::getModuleHealthState(
        const QString &moduleName,
        const CMSParameterRegistry &registry,
        const CMSCalculatedState &calculatedState) const
{
    const QList<CMSParameterFaultStatus> statuses =
            evaluateModule(
                moduleName,
                registry,
                calculatedState);

    CMSHealthState worstState = CMSHealthState::Normal;

    for (const CMSParameterFaultStatus &status : statuses)
    {
        if (static_cast<int>(status.state) >
            static_cast<int>(worstState))
        {
            worstState = status.state;
        }
    }

    return worstState;
}

// ============================================================
// 7. OVERALL SYSTEM HEALTH
// ============================================================

CMSHealthState CMSFaultSimulator::getSystemHealthState(
        const CMSParameterRegistry &registry,
        const CMSCalculatedState &calculatedState) const
{
    const QList<CMSParameterFaultStatus> statuses =
            evaluateAll(registry, calculatedState);

    CMSHealthState worstState = CMSHealthState::Normal;

    for (const CMSParameterFaultStatus &status : statuses)
    {
        if (static_cast<int>(status.state) >
            static_cast<int>(worstState))
        {
            worstState = status.state;
        }
    }

    return worstState;
}

// ============================================================
// 8. SCHEDULE IMMEDIATE FAULT
// ============================================================

bool CMSFaultSimulator::scheduleFault(
        const QString &moduleName,
        const QString &parameterName,
        double targetValue,
        double delaySeconds,
        const CMSParameterRegistry &registry,
        const QString &description)
{
    if (!registry.contains(moduleName, parameterName))
        return false;

    if (!std::isfinite(targetValue) ||
        !std::isfinite(delaySeconds) ||
        delaySeconds < 0.0)
    {
        return false;
    }

    const double triggerTime =
            simulationTimeSeconds + delaySeconds;

    if (!std::isfinite(triggerTime))
        return false;

    CMSScheduledFault fault;

    fault.moduleName = moduleName;
    fault.parameterName = parameterName;

    fault.targetValue = targetValue;
    fault.triggerTimeSeconds = triggerTime;
    fault.startTimeSeconds = simulationTimeSeconds;

    fault.triggered = false;
    fault.gradual = false;
    fault.description = description;

    scheduledFaults.append(fault);

    return true;
}

// ============================================================
// 9. SCHEDULE GRADUAL FAULT
// ============================================================



bool CMSFaultSimulator::scheduleProgressiveFault(
        const QString &moduleName,
        const QString &parameterName,
        const QString &direction,
        double faultAfterSeconds,
        double startValue,
        const CMSParameterRegistry &registry,
        double marginFraction)
{
    if (!registry.contains(moduleName, parameterName))
        return false;

    const CMSParameterInfo info =
            registry.getParameterInfo(moduleName, parameterName);

    const QString selectedDirection =
            direction.trimmed().toUpper();

    if (selectedDirection != "OVER" &&
        selectedDirection != "UNDER" &&
        selectedDirection != "OPTIMAL")
    {
        return false;
    }

    if (!std::isfinite(startValue) ||
        !std::isfinite(faultAfterSeconds) ||
        !std::isfinite(marginFraction) ||
        faultAfterSeconds < 0.0 ||
        marginFraction < 0.0)
    {
        return false;
    }

    double boundary = 0.0;
    double targetValue = 0.0;

    // ========================================================
    // CASE 1: OPTIMAL - GRADUAL RECOVERY
    // ========================================================

    if (selectedDirection == "OPTIMAL")
    {
        if (!std::isfinite(info.nominal))
            return false;

        // Restore towards the configured nominal value.
        boundary = info.nominal;
        targetValue = info.nominal;
    }

    // ========================================================
    // CASE 2: OVER / UNDER - GRADUAL FAULT
    // ========================================================

    else
    {
        if (!info.hasRange || !info.hasFaultThresholds ||
            !std::isfinite(info.minimum) ||
            !std::isfinite(info.maximum) ||
            !std::isfinite(info.faultMin) ||
            !std::isfinite(info.faultMax) ||
            info.minimum > info.maximum ||
            info.faultMin >= info.faultMax ||
            info.faultMin > info.minimum ||
            info.faultMax < info.maximum)
        {
            return false;
        }

        // Negative voltage rails use voltage magnitude.
        const bool moveUp = info.isNegativePolarity
                ? (selectedDirection == "UNDER")
                : (selectedDirection == "OVER");

        boundary = moveUp ? info.faultMax : info.faultMin;

        const double margin =
                (info.faultMax - info.faultMin) *
                marginFraction;

        targetValue = moveUp
                ? boundary + margin
                : boundary - margin;

        // Ensure the target is outside the fault limits.
        if (moveUp && targetValue <= boundary)
        {
            targetValue = std::nextafter(
                boundary,
                std::numeric_limits<double>::infinity()
            );
        }
        else if (!moveUp && targetValue >= boundary)
        {
            targetValue = std::nextafter(
                boundary,
                -std::numeric_limits<double>::infinity()
            );
        }
    }

    // ========================================================
    // CREATE SCHEDULE
    // ========================================================

    const double triggerTime =
            simulationTimeSeconds + faultAfterSeconds;

    if (!std::isfinite(boundary) ||
        !std::isfinite(targetValue) ||
        !std::isfinite(triggerTime))
    {
        return false;
    }

    CMSScheduledFault fault;

    fault.moduleName = moduleName;
    fault.parameterName = parameterName;

    fault.startValue = startValue;
    fault.startTimeSeconds = simulationTimeSeconds;

    fault.faultBoundaryValue = boundary;
    fault.targetValue = targetValue;

    fault.triggerTimeSeconds = triggerTime;
    fault.direction = selectedDirection;

    fault.gradual = true;
    fault.triggered = false;

    fault.description =
            QString("Progressive %1 for %2")
            .arg(selectedDirection, parameterName);

    scheduledFaults.append(fault);

    return true;
}


// ============================================================
// 10. CALCULATE GRADUAL FAULT VALUES
// ============================================================

QList<CMSScheduledFault> CMSFaultSimulator::progressiveFaultsAt(
        double timeSeconds) const
{
    QList<CMSScheduledFault> results;

    if (!std::isfinite(timeSeconds) ||
        timeSeconds < 0.0)
    {
        return results;
    }

    for (const CMSScheduledFault &fault : scheduledFaults)
    {
        if (!fault.gradual)
            continue;

        if (timeSeconds < fault.startTimeSeconds)
            continue;

        CMSScheduledFault currentFault = fault;

        // At or after deadline: apply faulty target.
        if (timeSeconds >= fault.triggerTimeSeconds)
        {
            currentFault.targetValue = fault.targetValue;
            currentFault.triggered = true;
        }
        else
        {
            const double duration =
                    fault.triggerTimeSeconds -
                    fault.startTimeSeconds;

            if (duration <= 0.0)
            {
                currentFault.targetValue = fault.targetValue;
                currentFault.triggered = true;
            }
            else
            {
                double progress =
                        (timeSeconds - fault.startTimeSeconds)
                        / duration;

                progress = std::max(
                    0.0,
                    std::min(1.0, progress)
                );

                // Linear interpolation toward threshold.
                const double interpolatedValue =
                        fault.startValue +
                        progress *
                        (fault.faultBoundaryValue -
                         fault.startValue);

                if (!std::isfinite(interpolatedValue))
                    continue;

                currentFault.targetValue =
                        interpolatedValue;

                currentFault.triggered = false;
            }
        }

        results.append(currentFault);
    }

    return results;
}

// ============================================================
// 11. FIND NEXT SCHEDULED EVENT
// ============================================================

bool CMSFaultSimulator::hasPendingFaultBefore(
        double endTimeSeconds,
        double &nextTriggerTime) const
{
    if (!std::isfinite(endTimeSeconds))
        return false;

    bool found = false;
    double earliest = endTimeSeconds;

    const double tolerance = 1e-9;

    for (const CMSScheduledFault &fault : scheduledFaults)
    {
        if (fault.gradual)
        {
            if (fault.triggerTimeSeconds <=
                simulationTimeSeconds + tolerance)
            {
                continue;
            }
        }
        else if (fault.triggered)
        {
            continue;
        }

        if (fault.triggerTimeSeconds <=
            endTimeSeconds + tolerance)
        {
            const double eventTime =
                    std::max(
                        simulationTimeSeconds,
                        fault.triggerTimeSeconds);

            if (!found || eventTime < earliest)
            {
                earliest = eventTime;
                found = true;
            }
        }
    }

    if (found)
        nextTriggerTime = earliest;

    return found;
}

// ============================================================
// 12. RETRIEVE DUE IMMEDIATE FAULTS
// ============================================================

QList<CMSScheduledFault> CMSFaultSimulator::popDueFaults(
        double currentTimeSeconds)
{
    QList<CMSScheduledFault> dueFaults;

    if (!std::isfinite(currentTimeSeconds) ||
        currentTimeSeconds < 0.0)
    {
        return dueFaults;
    }

    const double tolerance = 1e-9;

    for (int i = 0; i < scheduledFaults.size(); ++i)
    {
        CMSScheduledFault &fault = scheduledFaults[i];

        // Progressive faults are handled separately.
        if (fault.gradual || fault.triggered)
            continue;

        if (fault.triggerTimeSeconds <=
            currentTimeSeconds + tolerance)
        {
            fault.triggered = true;
            dueFaults.append(fault);
        }
    }

    return dueFaults;
}

// ============================================================
// 13. CANCEL FAULT FOR A SPECIFIC PARAMETER
// ============================================================

void CMSFaultSimulator::cancelFault(
        const QString &moduleName,
        const QString &parameterName)
{
    // Remove all schedules belonging to the selected
    // parameter, without affecting other parameters.

    for (int i = scheduledFaults.size() - 1;
         i >= 0;
         --i)
    {
        if (scheduledFaults.at(i).moduleName == moduleName &&
            scheduledFaults.at(i).parameterName == parameterName)
        {
            scheduledFaults.removeAt(i);
        }
    }
}

// ============================================================
// 14. CLEAR ALL FAULT SCHEDULES
// ============================================================

void CMSFaultSimulator::clearScheduledFaults()
{
    scheduledFaults.clear();
}

// ============================================================
// 15. RESET SIMULATION TIME
// ============================================================

void CMSFaultSimulator::resetSimulationTime()
{
    simulationTimeSeconds = 0.0;
}

// ============================================================
// 16. GET SIMULATION TIME
// ============================================================

double CMSFaultSimulator::getSimulationTime() const
{
    return simulationTimeSeconds;
}

// ============================================================
// 17. SET SIMULATION TIME
// ============================================================

void CMSFaultSimulator::setSimulationTime(
        double timeSeconds)
{
    if (std::isfinite(timeSeconds) &&
        timeSeconds >= 0.0)
    {
        simulationTimeSeconds = timeSeconds;
    }
}

// ============================================================
// 18. GET SCHEDULED FAULTS
// ============================================================

QList<CMSScheduledFault>
CMSFaultSimulator::getScheduledFaults() const
{
    QList<CMSScheduledFault> results = scheduledFaults;

    // Reflect completed gradual fault schedules.

    for (int i = 0; i < results.size(); ++i)
    {
        if (results[i].gradual &&
            simulationTimeSeconds >=
                results[i].triggerTimeSeconds)
        {
            results[i].triggered = true;
        }
    }

    return results;
}
