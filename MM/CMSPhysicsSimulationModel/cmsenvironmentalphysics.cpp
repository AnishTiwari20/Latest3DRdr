
#include "cmsenvironmentalphysics.h"

#include <cmath>

// ============================================================
// 1. CONSTRUCTOR
// ============================================================

CMSEnvironmentalPhysics::CMSEnvironmentalPhysics()
{
}


// ============================================================
// 2. SATURATION VAPOUR PRESSURE
// ============================================================

// Formula:
// es(T) = 6.112 * exp((17.67 * T) / (T + 243.5))
//
// T  = Temperature in Celsius
// es = Saturation vapour pressure in hPa

double CMSEnvironmentalPhysics::saturationVaporPressure(
        double temperatureC) const
{
    // Validate temperature before calculation.
    // Allow temperatures outside normal operating limits
    // so that injected faults can still be evaluated.

    if (!std::isfinite(temperatureC) ||
        temperatureC < -100.0 ||
        temperatureC > 150.0)
    {
        return 0.0;
    }

    const double saturation =
            6.112 *
            std::exp(
                (17.67 * temperatureC) /
                (temperatureC + 243.5)
            );

    if (!std::isfinite(saturation) ||
        saturation <= 0.0)
    {
        return 0.0;
    }

    return saturation;
}


// ============================================================
// 3. INITIALIZE ENVIRONMENTAL VALUES
// ============================================================

CMSEnvironmentalResult
CMSEnvironmentalPhysics::initialize(
        double temperatureC,
        double relativeHumidity) const
{
    CMSEnvironmentalResult result;

    // Calculate saturation vapour pressure.

    const double saturation =
            saturationVaporPressure(temperatureC);

    // Validate environmental input.
    //
    // Humidity above 100% is permitted up to 200%
    // for fault simulation and supersaturation detection.

    if (saturation <= 0.0 ||
        !std::isfinite(relativeHumidity) ||
        relativeHumidity < 0.0 ||
        relativeHumidity > 200.0)
    {
        result.message =
                "Invalid initial environmental values.";

        return result;
    }

    // Store received temperature and humidity.

    result.temperatureC = temperatureC;
    result.relativeHumidity = relativeHumidity;

    // Store saturation vapour pressure.

    result.saturationVaporPressureHpa =
            saturation;

    // Calculate actual vapour pressure.
    //
    // e = (RH / 100) * es(T)

    result.actualVaporPressureHpa =
            (relativeHumidity / 100.0) *
            saturation;

    // Check for supersaturation.

    result.supersaturated =
            relativeHumidity > 100.0;

    // Validate calculated values.

    if (!std::isfinite(result.actualVaporPressureHpa))
    {
        result.message =
                "Actual vapour pressure calculation failed.";

        return result;
    }

    result.valid = true;

    if (result.supersaturated)
    {
        result.message =
                "Supersaturated state: condensation risk.";
    }
    else
    {
        result.message =
                "Environmental state initialized.";
    }

    return result;
}


// ============================================================
// 4. TEMPERATURE CHANGE
// ============================================================

// When temperature changes, assume actual vapour
// pressure remains constant.
//
// RH = 100 * e / es(T)
//
// As temperature increases, relative humidity
// generally decreases when vapour pressure is fixed.

CMSEnvironmentalResult
CMSEnvironmentalPhysics::changeTemperature(
        double newTemperatureC,
        double previousVaporPressureHpa) const
{
    CMSEnvironmentalResult result;

    // Calculate saturation pressure at new temperature.

    const double saturation =
            saturationVaporPressure(newTemperatureC);

    // Validate input.

    if (saturation <= 0.0 ||
        !std::isfinite(previousVaporPressureHpa) ||
        previousVaporPressureHpa < 0.0)
    {
        result.message =
                "Invalid temperature or vapour pressure.";

        return result;
    }

    // Store new temperature.

    result.temperatureC =
            newTemperatureC;

    // Store saturation pressure at new temperature.

    result.saturationVaporPressureHpa =
            saturation;

    // Preserve actual vapour pressure.

    result.actualVaporPressureHpa =
            previousVaporPressureHpa;

    // Calculate new relative humidity.
    //
    // RH = 100 * e / es(T)

    result.relativeHumidity =
            100.0 *
            previousVaporPressureHpa /
            saturation;

    // Validate result.

    if (!std::isfinite(result.relativeHumidity))
    {
        result.message =
                "Relative humidity calculation failed.";

        return result;
    }

    // Detect supersaturation.

    result.supersaturated =
            result.relativeHumidity > 100.0;

    result.valid = true;

    if (result.supersaturated)
    {
        result.message =
                "Supersaturated state: condensation risk.";
    }
    else
    {
        result.message =
                "Temperature dependency calculated.";
    }

    return result;
}


// ============================================================
// 5. HUMIDITY CHANGE
// ============================================================

// When relative humidity changes while temperature
// is fixed, recalculate actual vapour pressure.
//
// e = (RH / 100) * es(T)

CMSEnvironmentalResult
CMSEnvironmentalPhysics::changeHumidity(
        double temperatureC,
        double newRelativeHumidity) const
{
    // Calculate environmental state using
    // the new humidity and unchanged temperature.

    CMSEnvironmentalResult result =
            initialize(
                temperatureC,
                newRelativeHumidity
            );

    if (result.valid && !result.supersaturated)
    {
        result.message =
                "Humidity dependency calculated.";
    }

    return result;
}
