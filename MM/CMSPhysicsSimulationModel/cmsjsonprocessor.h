
#ifndef CMSJSONPROCESSOR_H
#define CMSJSONPROCESSOR_H

#include <QString>
#include <QByteArray>
#include <QJsonObject>

// Forward declaration of our new physics simulator class.
class CMSPhysicsSimulatorModel;

// ============================================================
// CMS JSON PROCESSOR
// ============================================================

class CMSJsonProcessor
{
public:
    CMSJsonProcessor();

    // ========================================================
    // 1. READ JSON FILE
    // ========================================================

    // Read a JSON file and convert its contents
    // into a QJsonObject.
    bool readJsonFile(
        const QString &filePath,
        QJsonObject &jsonObject,
        QString *errorMessage = nullptr
    ) const;

    // ========================================================
    // 2. WRITE JSON FILE
    // ========================================================

    // Save a QJsonObject into a JSON file.
    //
    // This will be useful for continuously updating
    // cms_latest_output.json during the simulation.
    bool writeJsonFile(
        const QString &filePath,
        const QJsonObject &jsonObject,
        QString *errorMessage = nullptr
    ) const;

    // ========================================================
    // 3. PROCESS FRONTEND INPUT
    // ========================================================

    // Read frontend parameter updates from JSON.
    //
    // Expected parameter fields:
    //     module
    //     parameter
    //     current_value
    //     status
    //
    // Pass valid registered parameters to the
    // CMSPhysicsSimulatorModel for processing.
    //
    // Parameters not used by the model will be ignored.
    bool parseInput(
        const QJsonObject &inputObject,
        CMSPhysicsSimulatorModel &model,
        QString *errorMessage = nullptr
    ) const;

    // ========================================================
    // 4. CREATE SIMULATION OUTPUT
    // ========================================================

    // Generate a JSON object containing:
    //
    //     - Simulation time
    //     - Parameter values
    //     - Calculated dependent values
    //     - Parameter health statuses
    //     - Module health
    //     - Overall system health
    //
    // messageId and scenarioId identify the
    // frontend request and simulation scenario.
    QJsonObject createOutput(
        const CMSPhysicsSimulatorModel &model,
        const QString &messageId = QString(),
        const QString &scenarioId = QString()
    ) const;

    // ========================================================
    // 5. PROCESS COMPLETE JSON REQUEST
    // ========================================================

    // Convert incoming JSON bytes into parameter updates,
    // process them through the physics simulator,
    // and return the calculated JSON response.
    bool processRequest(
        const QByteArray &requestJson,
        CMSPhysicsSimulatorModel &model,
        QByteArray &responseJson,
        QString *errorMessage = nullptr
    ) const;
};

#endif // CMSJSONPROCESSOR_H
