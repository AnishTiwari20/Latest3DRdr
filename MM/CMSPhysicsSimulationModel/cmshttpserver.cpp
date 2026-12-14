
#include "cmshttpserver.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QDebug>
#include <QHostAddress>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QTcpSocket>
#include <QList>
#include <QByteArray>

// ============================================================
// 1. CONSTRUCTOR
// ============================================================

CMSHttpServer::CMSHttpServer(QObject *parent)
    : QObject(parent),
      server(this)
{
    connect(
        &server,
        &QTcpServer::newConnection,
        this,
        &CMSHttpServer::handleNewConnection
    );

    // Advance physics automatically every second.

    simulationTimer.setInterval(1000);
    simulationTimer.setTimerType(Qt::PreciseTimer);

    connect(
        &simulationTimer,
        &QTimer::timeout,
        this,
        &CMSHttpServer::onSimulationTick
    );
}

// ============================================================
// 2. START SERVER
// ============================================================

bool CMSHttpServer::startServer(quint16 port)
{
    const QString applicationDirectory =
            QCoreApplication::applicationDirPath();

    const QString thresholdPath =
            QDir(applicationDirectory).filePath(
                "cmsparameter_threshold.json"
            );

    outputFilePath =
            QDir(applicationDirectory).filePath(
                "cms_latest_output.json"
            );

    if (!QFileInfo::exists(thresholdPath))
    {
        qCritical() << "Threshold file not found:"
                    << thresholdPath;
        return false;
    }

    if (!physicsModel.loadThresholdsFromJson(
            thresholdPath))
    {
        qCritical() << "Threshold loading failed.";
        return false;
    }

    if (!physicsModel.initializeNominalValues())
    {
        qCritical() << "Nominal initialization failed.";
        return false;
    }

    // Generate the initial simulation snapshot.

    QString errorMessage;

    if (!updateLatestOutput(&errorMessage))
    {
        qCritical() << "Initial output failed:"
                    << errorMessage;
        return false;
    }

    // Preserve our original localhost REST server.

    if (!server.listen(QHostAddress::LocalHost, port))
    {
        qCritical() << "Server failed:"
                    << server.errorString();
        return false;
    }

    // Start continuous simulation.

    simulationTimer.start();

    qDebug() << "CMS HTTP Server started.";
    qDebug() << "Port:" << port;
    qDebug() << "Simulation interval: 1 second";
    qDebug() << "Latest JSON:" << outputFilePath;

    return true;
}

// ============================================================
// 3. UPDATE LATEST JSON
// ============================================================

bool CMSHttpServer::updateLatestOutput(
        QString *errorMessage)
{
    // Create output for all registered and
    // additionally calculated parameters.

    QJsonObject newOutput =
            jsonProcessor.createOutput(
                physicsModel,
                lastMessageId,
                lastScenarioId
            );

    // Save a complete snapshot to disk.

    if (!jsonProcessor.writeJsonFile(
            outputFilePath,
            newOutput,
            errorMessage))
    {
        return false;
    }

    // Update cached response only after file save.

    latestOutput = newOutput;

    if (errorMessage)
        errorMessage->clear();

    return true;
}

// ============================================================
// 4. CONTINUOUS SIMULATION TICK
// ============================================================

void CMSHttpServer::onSimulationTick()
{
    // One timer event advances the physics model
    // by one simulation second.

    if (!physicsModel.advanceTime(1.0))
    {
        qCritical()
            << "Simulation advancement failed.";

        simulationTimer.stop();
        return;
    }

    QString errorMessage;

    if (!updateLatestOutput(&errorMessage))
    {
        qCritical()
            << "Failed to update simulation JSON:"
            << errorMessage;

        simulationTimer.stop();
        return;
    }

    qDebug()
        << "[SIMULATION]"
        << "Time:"
        << physicsModel.getSimulationTime()
        << "Overall:"
        << latestOutput.value(
            "overall_status").toString();
}

// ============================================================
// 5. HANDLE NEW CONNECTIONS
// ============================================================

void CMSHttpServer::handleNewConnection()
{
    while (server.hasPendingConnections())
    {
        QTcpSocket *client =
                server.nextPendingConnection();

        if (!client)
            continue;

        connect(
            client,
            &QTcpSocket::readyRead,
            this,
            [this, client]()
            {
                handleClientRequest(client);
            }
        );

        connect(
            client,
            &QTcpSocket::disconnected,
            client,
            &QObject::deleteLater
        );
    }
}

// ============================================================
// 6. HANDLE HTTP REQUEST
// ============================================================

void CMSHttpServer::handleClientRequest(
        QTcpSocket *client)
{
    if (!client)
        return;

    if (client->property("handled").toBool())
        return;

    QByteArray request =
            client->property(
                "requestData").toByteArray();

    request += client->readAll();

    const int maxHeaderSize = 8192;
    const int maxBodySize = 65536;

    if (request.size() >
        maxHeaderSize + maxBodySize + 4)
    {
        client->disconnectFromHost();
        return;
    }

    client->setProperty("requestData", request);

    const int headerEnd =
            request.indexOf("\r\n\r\n");

    // Wait for complete HTTP headers.

    if (headerEnd < 0)
    {
        if (request.size() > maxHeaderSize)
            client->disconnectFromHost();

        return;
    }

    if (headerEnd > maxHeaderSize)
    {
        client->disconnectFromHost();
        return;
    }

    const QList<QByteArray> lines =
            request.left(headerEnd).split('\n');

    if (lines.isEmpty())
    {
        client->disconnectFromHost();
        return;
    }

    const QList<QByteArray> requestLine =
            lines.first().trimmed().split(' ');

    if (requestLine.size() < 3)
    {
        client->disconnectFromHost();
        return;
    }

    const QByteArray method = requestLine.at(0);
    const QByteArray path = requestLine.at(1);

    int contentLength = -1;

    // Read Content-Length for POST requests.

    for (int i = 1; i < lines.size(); ++i)
    {
        const QByteArray line =
                lines.at(i).trimmed();

        const int separator = line.indexOf(':');

        if (separator < 0)
            continue;

        const QByteArray name =
                line.left(separator)
                    .trimmed()
                    .toLower();

        if (name == "content-length")
        {
            bool ok = false;

            contentLength =
                    line.mid(separator + 1)
                        .trimmed()
                        .toInt(&ok);

            if (!ok ||
                contentLength < 0 ||
                contentLength > maxBodySize)
            {
                client->disconnectFromHost();
                return;
            }
        }
    }

    // Wait for the entire POST JSON body.

    if (method == "POST" &&
        path == "/process")
    {
        if (contentLength < 0)
        {
            client->disconnectFromHost();
            return;
        }

        const int receivedBodyLength =
                request.size() - headerEnd - 4;

        if (receivedBodyLength < contentLength)
            return;
    }

    client->setProperty("handled", true);

    QJsonObject response;

    int statusCode = 200;
    QByteArray reason = "OK";

    // ========================================================
    // GET /health
    // ========================================================

    if (method == "GET" &&
        path == "/health")
    {
        response.insert("status", "OK");

        response.insert(
            "message",
            "CMS Physics Server is running"
        );

        response.insert(
            "simulation_time_seconds",
            physicsModel.getSimulationTime()
        );

        response.insert(
            "simulation_running",
            simulationTimer.isActive()
        );
    }

    // ========================================================
    // GET /status
    // ========================================================

    else if (method == "GET" &&
             path == "/status")
    {
        // Return the latest full physics snapshot.

        response = latestOutput;
    }

    // ========================================================
    // POST /process
    // ========================================================

    else if (method == "POST" &&
             path == "/process")
    {
        const QByteArray jsonData =
                request.mid(
                    headerEnd + 4,
                    contentLength
                );

        QByteArray resultJson;
        QString errorMessage;

        const bool success =
                jsonProcessor.processRequest(
                    jsonData,
                    physicsModel,
                    resultJson,
                    &errorMessage
                );

        if (!success)
        {
            statusCode = 400;
            reason = "Bad Request";

            response.insert("status", "error");
            response.insert(
                "message",
                errorMessage
            );
        }
        else
        {
            // Preserve request identifiers.

            QJsonParseError parseError;

            const QJsonDocument requestDocument =
                    QJsonDocument::fromJson(
                        jsonData,
                        &parseError
                    );

            if (parseError.error ==
                    QJsonParseError::NoError &&
                requestDocument.isObject())
            {
                const QJsonObject requestObject =
                        requestDocument.object();

                if (requestObject.contains("message_id"))
                {
                    lastMessageId =
                            requestObject.value(
                                "message_id").toString();
                }

                if (requestObject.contains("scenario_id"))
                {
                    lastScenarioId =
                            requestObject.value(
                                "scenario_id").toString();
                }
            }

            // Update the JSON snapshot immediately
            // after processing this request.

            if (!updateLatestOutput(&errorMessage))
            {
                statusCode = 500;
                reason = "Internal Server Error";

                response.insert("status", "error");
                response.insert(
                    "message",
                    "Physics processed, but JSON "
                    "snapshot could not be saved: " +
                    errorMessage
                );
            }
            else
            {
                response = latestOutput;

                qDebug()
                    << "Physics request completed.";
            }
        }
    }

    // ========================================================
    // UNKNOWN ENDPOINT
    // ========================================================

    else
    {
        statusCode = 404;
        reason = "Not Found";

        response.insert("status", "error");
        response.insert(
            "message",
            "REST endpoint not found"
        );
    }

    // ========================================================
    // SEND JSON HTTP RESPONSE
    // ========================================================

    const QByteArray body =
            QJsonDocument(response).toJson(
                QJsonDocument::Compact
            );

    QByteArray header;

    header.append("HTTP/1.1 ");
    header.append(QByteArray::number(statusCode));
    header.append(" ");
    header.append(reason);
    header.append("\r\n");

    header.append(
        "Content-Type: application/json\r\n"
    );

    header.append("Content-Length: ");
    header.append(
        QByteArray::number(body.size())
    );
    header.append("\r\n");

    header.append(
        "Connection: close\r\n\r\n"
    );

    client->write(header);
    client->write(body);
    client->disconnectFromHost();
}
