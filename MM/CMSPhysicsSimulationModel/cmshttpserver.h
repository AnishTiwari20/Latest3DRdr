
#ifndef CMSHTTPSERVER_H
#define CMSHTTPSERVER_H

#include <QObject>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>
#include <QJsonObject>
#include <QString>
#include <QNetworkAccessManager>
#include <QNetworkRequest>
#include <QNetworkReply>

#include "cmsphysicssimulatormodel.h"
#include "cmsjsonprocessor.h"

// ============================================================
// CMS HTTP SERVER
// ============================================================

class CMSHttpServer : public QObject
{
public:

    // --------------------------------------------------------
    // 1. CONSTRUCTOR
    // --------------------------------------------------------

    explicit CMSHttpServer(QObject *parent = nullptr);

    // --------------------------------------------------------
    // 2. START REST SERVER
    // --------------------------------------------------------

    // Initialize physics model, load thresholds,
    // start listening for requests, and start
    // continuous simulation.

    bool startServer(quint16 port = 8080);

private:
    // REST client for future communication
    // with the actual CMS system.
    QNetworkAccessManager networkManager;

    // ========================================================
    // 3. HTTP REQUEST HANDLING
    // ========================================================

    // Handle incoming TCP connections.
    void handleNewConnection();

    // Process HTTP requests.
    //
    // Supported endpoints:
    //
    // GET /health
    //     Check whether the server is running.
    //
    // POST /process
    //     Accept parameter updates and fault commands.
    //
    // GET /status
    //     Return the latest physics simulation output.

    void handleClientRequest(QTcpSocket *client);

    // ========================================================
    // 4. CONTINUOUS SIMULATION
    // ========================================================

    // Called automatically every second.
    //
    // Advances the simulation clock and updates
    // all dependent physics parameters.

    void onSimulationTick();

    // ========================================================
    // 5. UPDATE LATEST JSON OUTPUT
    // ========================================================

    // Generate a complete JSON snapshot and save it
    // to cms_latest_output.json.
    //
    // Returns false if writing fails.

    bool updateLatestOutput(
        QString *errorMessage = nullptr
    );

    // ========================================================
    // 6. SERVER COMPONENTS
    // ========================================================

    // TCP server for REST communication.
    QTcpServer server;

    // Persistent physics simulation model.
    CMSPhysicsSimulatorModel physicsModel;

    // JSON request and response processor.
    CMSJsonProcessor jsonProcessor;

    // Timer for continuous simulation.
    QTimer simulationTimer;

    // ========================================================
    // 7. LATEST SIMULATION OUTPUT
    // ========================================================

    // Latest complete JSON snapshot returned
    // by GET /status.

    QJsonObject latestOutput;

    // Full path of continuously updated JSON file.
    QString outputFilePath;

    // Metadata from the most recent frontend request.
    QString lastMessageId;
    QString lastScenarioId;
};

#endif // CMSHTTPSERVER_H
