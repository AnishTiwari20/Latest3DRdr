
#ifndef CMSRESTCLIENT_H
#define CMSRESTCLIENT_H

#include <QObject>
#include <QString>
#include <QUrl>
#include <QJsonObject>

#include <QNetworkAccessManager>
#include <QNetworkRequest>
#include <QNetworkReply>

// ============================================================
// CMS REST CLIENT
// ============================================================
//
// Sends HTTP requests to CMSHttpServer.
//
// Supported operations:
//
// GET  /health
// GET  /status
// POST /process
//
// Uses QNetworkAccessManager for asynchronous
// communication.
//
// ============================================================

class CMSRestClient : public QObject
{
    Q_OBJECT

public:

    // --------------------------------------------------------
    // 1. CONSTRUCTOR
    // --------------------------------------------------------

    explicit CMSRestClient(
        const QUrl &serverUrl =
            QUrl("http://127.0.0.1:8080"),
        QObject *parent = nullptr
    );

    // --------------------------------------------------------
    // 2. CHECK SERVER HEALTH
    // --------------------------------------------------------

    // Send GET /health.
    void getHealth();

    // --------------------------------------------------------
    // 3. REQUEST LATEST SIMULATION STATUS
    // --------------------------------------------------------

    // Send GET /status.
    // Receives the latest calculated physics JSON.

    void getStatus();

    // --------------------------------------------------------
    // 4. SEND GENERAL JSON REQUEST
    // --------------------------------------------------------

    // Send POST /process.
    //
    // Can contain:
    // - Parameter updates
    // - Fault commands
    // - Simulation commands

    void sendProcessRequest(
        const QJsonObject &requestObject
    );

    // --------------------------------------------------------
    // 5. SEND PARAMETER UPDATE
    // --------------------------------------------------------

    // Example:
    //
    // moduleName    = "psu_health_status"
    // parameterName = "rdp_voltage"
    // value         = 5.5

    void sendParameterUpdate(
        const QString &moduleName,
        const QString &parameterName,
        double value
    );

    // --------------------------------------------------------
    // 6. SEND FAULT COMMAND
    // --------------------------------------------------------

    // direction:
    // OVER
    // UNDER
    // OPTIMAL
    //
    // faultAfterSeconds:
    // Time for fault progression or recovery.

    void sendFaultCommand(
        const QString &moduleName,
        const QString &parameterName,
        const QString &direction,
        double faultAfterSeconds
    );

signals:

    // --------------------------------------------------------
    // 7. SUCCESSFUL HTTP RESPONSE
    // --------------------------------------------------------

    // Emitted after receiving a successful JSON response.
    //
    // operation:
    // GET_HEALTH
    // GET_STATUS
    // POST_PROCESS
    //
    // httpStatus:
    // HTTP status code, normally 200.

    void responseReceived(
        const QString &operation,
        int httpStatus,
        const QJsonObject &response
    );

    // --------------------------------------------------------
    // 8. REQUEST FAILURE
    // --------------------------------------------------------

    // Emitted on connection errors, HTTP errors,
    // or invalid JSON responses.

    void requestFailed(
        const QString &operation,
        int httpStatus,
        const QString &errorMessage
    );

private:

    // ========================================================
    // NETWORK COMPONENTS
    // ========================================================

    QNetworkAccessManager networkManager;

    // Base server address.
    QUrl serverUrl;

    // ========================================================
    // INTERNAL HTTP FUNCTIONS
    // ========================================================

    // Send HTTP GET request.
    void sendGet(
        const QString &endpoint,
        const QString &operation
    );

    // Send HTTP POST with JSON body.
    void sendPost(
        const QString &endpoint,
        const QJsonObject &requestObject,
        const QString &operation
    );

    // Handle response from QNetworkReply.
    void handleReply(
        QNetworkReply *reply,
        const QString &operation
    );
};

#endif // CMSRESTCLIENT_H
