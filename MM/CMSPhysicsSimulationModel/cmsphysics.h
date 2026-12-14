#ifndef CMSPHYSICS_H
#define CMSPHYSICS_H

// Combined declarations of the existing electrothermal physics
// and electrical channel processor classes. Implementations are
// in cmsphysics.cpp; no class APIs or calculation logic changed.

#include <QString>
#include <QMap>
#include "cmsparameterdata.h"

// ------------------------------------------------------------
// Electrothermal types and class (original declarations)
// ------------------------------------------------------------

// ============================================================
// 1. ELECTRICAL DRIVE MODE
// ============================================================

enum class CMSElectricalDriveMode
{
    HoldBoth,       // Preserve supplied voltage and current
    VoltageDriven,  // Preserve voltage; calculate current
    CurrentDriven   // Preserve current; calculate voltage
};

// ============================================================
// 2. ELECTRICAL AND THERMAL CONFIGURATION
// ============================================================

struct CMSElectroThermalConfig
{
    // Electrical properties
    double loadResistanceOhm;
    double internalResistanceOhm;

    // Temperature-dependent resistance properties
    double temperatureCoefficientPerC;
    double referenceTemperatureC;

    // Thermal properties
    double thermalResistanceCPerW;
    double thermalCapacitanceJPerC;
    double ambientTemperatureC;

    // Preserve negative voltage polarity for IFF rails
    bool isNegativeRail;

    CMSElectroThermalConfig()
        : loadResistanceOhm(0.625),
          internalResistanceOhm(0.05),
          temperatureCoefficientPerC(0.0039),
          referenceTemperatureC(25.0),
          thermalResistanceCPerW(2.0),
          thermalCapacitanceJPerC(100.0),
          ambientTemperatureC(25.0),
          isNegativeRail(false)
    {
    }
};

// ============================================================
// 3. ELECTRO-THERMAL CALCULATION RESULT
// ============================================================

struct CMSElectroThermalResult
{
    double voltage;
    double current;
    double electricalPower;

    double loadResistance;
    double internalResistance;
    double internalPowerLoss;

    double componentTemperature;

    // Number of iterations performed
    int iterations;

    // Indicates whether calculations succeeded
    bool valid;

    QString message;

    CMSElectroThermalResult()
        : voltage(0.0),
          current(0.0),
          electricalPower(0.0),
          loadResistance(0.0),
          internalResistance(0.0),
          internalPowerLoss(0.0),
          componentTemperature(0.0),
          iterations(0),
          valid(false)
    {
    }
};

// ============================================================
// 4. ELECTRO-THERMAL PHYSICS CLASS
// ============================================================

class CMSElectroThermalPhysics
{
public:
    CMSElectroThermalPhysics();

    // Calculate coupled electrical and thermal behaviour.
    //
    // Supported calculations:
    //
    // 1. Temperature-dependent resistance:
    //    R(T) = R0 * [1 + alpha * (T - Tref)]
    //
    // 2. Voltage-driven current:
    //    I = |V| / R(T)
    //
    // 3. Current-driven voltage:
    //    |V| = I * R(T)
    //
    // 4. Electrical power:
    //    P = |V * I|
    //
    // 5. Internal power loss:
    //    Ploss = I^2 * Rinternal(T)
    //
    // 6. Equilibrium temperature:
    //    Teq = Tambient + Ploss * Rthermal
    //
    // 7. Thermal time constant:
    //    tau = Rthermal * Cthermal
    //
    // 8. Transient temperature:
    //    Tnew = Teq + (Tprevious - Teq) * exp(-dt/tau)
    //
    // The implementation iterates to account for
    // temperature-dependent electrical resistance.

    CMSElectroThermalResult calculate(
        double voltage,
        double current,
        CMSElectricalDriveMode driveMode,
        double previousTemperatureC,
        double timeStepSeconds,
        const CMSElectroThermalConfig &config
    ) const;

private:
    // Calculate resistance at a specified temperature.
    double temperatureResistance(
        double baseResistance,
        double temperatureC,
        const CMSElectroThermalConfig &config
    ) const;
};

// ------------------------------------------------------------
// Channel processor (original declaration)
// ------------------------------------------------------------

// --------------------------------
// ELECTRICAL CHANNEL PROCESSOR
// --------------------------------

class CMSChannelProcessor
{
public:
    CMSChannelProcessor();

    // Process incoming or fault-injected
    // parameter values for a module.
    bool processModule(
        const QString &moduleName,
        const CMSParameterState &inputState,
        CMSCalculatedState &calculatedState
    );

    // Advance the electrical and thermal
    // calculations by a given time interval.
    bool advanceTime(
        double timeStepSeconds,
        CMSCalculatedState &calculatedState
    );

    // Set the surrounding temperature
    // used in thermal calculations.
    bool setAmbientTemperature(
        double temperatureC
    );

    // Return the current ambient temperature.
    double getAmbientTemperature() const;

private:
    // Performs coupled electrical-thermal calculations.
    CMSElectroThermalPhysics electroThermalPhysics;

    // Remember whether voltage, current,
    // or both values are controlled.
    QMap<QString, CMSElectricalDriveMode> channelModes;

    // Store the effective base resistance
    // separately for each electrical channel.
    QMap<QString, double> channelBaseResistances;

    // Ambient temperature in degrees Celsius.
    double ambientTemperatureC;

    // Process an individual electrical channel.
    bool processChannel(
        const QString &moduleName,
        const QString &voltageName,
        const QString &currentName,
        const QString &statePrefix,
        double nominalResistanceOhm,
        bool isNegativeRail,
        const CMSParameterState &inputState,
        CMSCalculatedState &calculatedState
    );

    // Calculate voltage, current, power,
    // resistance and component temperature,
    // then store the results.
    bool calculateAndStore(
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
        CMSCalculatedState &calculatedState
    );
};

#endif // CMSPHYSICS_H
