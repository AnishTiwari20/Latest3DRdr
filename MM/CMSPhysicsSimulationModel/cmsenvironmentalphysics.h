
#ifndef CMSENVIRONMENTALPHYSICS_H
#define CMSENVIRONMENTALPHYSICS_H

#include <QString>

// ============================================================
// 1. ENVIRONMENTAL CALCULATION RESULT
// ============================================================

struct CMSEnvironmentalResult
{
    // Environmental parameter values.
    double temperatureC;
    double relativeHumidity;

    // Saturation vapour pressure in hPa.
    double saturationVaporPressureHpa;

    // Actual vapour pressure in hPa.
    double actualVaporPressureHpa;

    // Indicates whether calculation succeeded.
    bool valid;

    // Indicates whether relative humidity exceeds 100%.
    bool supersaturated;

    // Description of calculation result.
    QString message;

    CMSEnvironmentalResult()
        : temperatureC(0.0),
          relativeHumidity(0.0),
          saturationVaporPressureHpa(0.0),
          actualVaporPressureHpa(0.0),
          valid(false),
          supersaturated(false)
    {
    }
};

// ============================================================
// 2. ENVIRONMENTAL PHYSICS CLASS
// ============================================================

class CMSEnvironmentalPhysics
{
public:
    CMSEnvironmentalPhysics();

    // Initialize temperature, humidity and vapour pressure.
    CMSEnvironmentalResult initialize(
        double temperatureC,
        double relativeHumidity
    ) const;

    // Recalculate humidity when temperature changes.
    // Assumes actual vapour pressure remains constant.
    CMSEnvironmentalResult changeTemperature(
        double newTemperatureC,
        double previousVaporPressureHpa
    ) const;

    // Recalculate vapour pressure when humidity changes.
    // Temperature remains unchanged.
    CMSEnvironmentalResult changeHumidity(
        double temperatureC,
        double newRelativeHumidity
    ) const;

private:
    // Calculate saturation vapour pressure at a
    // specified temperature in degrees Celsius.
    double saturationVaporPressure(
        double temperatureC
    ) const;
};

#endif // CMSENVIRONMENTALPHYSICS_H
