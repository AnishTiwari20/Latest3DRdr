
#include "cmsrestclient.h"

#include <QDebug>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QJsonValue>
#include <QVariant>

#include <cmath>

// ============================================================
// 1. CONSTRUCTOR
// ============================================================

CMSRestClient::CMSRestClient(
        const QUrl &serverUrl,
        QObject *parent)
    : QObject(parent),
      serverUrl(serverUrl)
{
    qDebug() << "CMS REST Client initialized.";
    qDebug() << "Server URL:" << this->serverUrl.toString();
}

// ============================================================
// 2. GET SERVER HEALTH
// ============================================================

void CMSRestClient::getHealth()
{
    qDebug() << "[CLIENT] Sending GET /health";

    sendGet(
        "/health",
        "GET_HEALTH"
    );
}

// ============================================================
// 3. GET LATEST PHYSICS STATUS
// ============================================================

void CMSRestClient::getStatus()
{
    qDebug() << "[CLIENT] Sending GET /status";

    sendGet(
        "/status",
        "GET_STATUS"
    );
}

// ============================================================
// 4. SEND GENERAL JSON REQUEST
// ============================================================

void CMSRestClient::sendProcessRequest(
        const QJsonObject &requestObject)
{
    qDebug() << "[CLIENT] Sending POST /process";

    sendPost(
        "/process",
        requestObject,
        "POST_PROCESS"
    );
}

// ============================================================
// 5. SEND PARAMETER UPDATE
// ============================================================

void CMSRestClient::sendParameterUpdate(
        const QString &moduleName,
        const QString &parameterName,
        double value)
{
    if (moduleName.isEmpty() ||
        parameterName.isEmpty() ||
        !std::isfinite(value))
    {
        emit requestFailed(
            "POST_PROCESS",
            0,
            "Invalid parameter update."
        );

        return;
    }

    // Create one parameter object.

    QJsonObject parameter;

    parameter.insert(
        "module",
        moduleName
    );

    parameter.insert(
        "parameter",
        parameterName
    );

    parameter.insert(
        "current_value",
        value
    );

    // Add the parameter to the array.

    QJsonArray parameters;
    parameters.append(parameter);

    // Build complete request.

    QJsonObject request;

    request.insert(
        "parameters",
        parameters
    );

    qDebug()
        << "[CLIENT] Parameter update:"
        << moduleName
        << parameterName
        << value;

    sendProcessRequest(request);
}

// ============================================================
// 6. SEND FAULT COMMAND
// ============================================================

void CMSRestClient::sendFaultCommand(
        const QString &moduleName,
        const QString &parameterName,
        const QString &direction,
        double faultAfterSeconds)
{
    const QString selectedDirection =
            direction.trimmed().toUpper();

    // Validate the three supported directions.

    if (selectedDirection != "OVER" &&
        selectedDirection != "UNDER" &&
        selectedDirection != "OPTIMAL")
    {
        emit requestFailed(
            "POST_PROCESS",
            0,
            "Direction must be OVER, UNDER or OPTIMAL."
        );

        return;
    }

    if (moduleName.isEmpty() ||
        parameterName.isEmpty() ||
        !std::isfinite(faultAfterSeconds) ||
        faultAfterSeconds < 0.0)
    {
        emit requestFailed(
            "POST_PROCESS",
            0,
            "Invalid fault command values."
        );

        return;
    }

    // Create fault command.

    QJsonObject fault;

    fault.insert(
        "module",
        moduleName
    );

    fault.insert(
        "parameter",
        parameterName
    );

    fault.insert(
        "direction",
        selectedDirection
    );

    // Duration applies to OVER, UNDER and OPTIMAL.

    fault.insert(
        "fault_after_seconds",
        faultAfterSeconds
    );

    // Create scheduled faults array.

    QJsonArray faults;
    faults.append(fault);

    // Create simulation object.

    QJsonObject simulation;

    simulation.insert(
        "scheduled_faults",
        faults
    );

    // Create complete request.

    QJsonObject request;

    request.insert(
        "simulation",
        simulation
    );

    qDebug()
        << "[CLIENT] Fault command:"
        << moduleName
        << parameterName
        << selectedDirection
        << "Duration:"
        << faultAfterSeconds;

    sendProcessRequest(request);
}

// ============================================================
// 7. SEND HTTP GET REQUEST
// ============================================================

void CMSRestClient::sendGet(
        const QString &endpoint,
        const QString &operation)
{
    const QUrl url =
            serverUrl.resolved(
                QUrl(endpoint)
            );

    if (!url.isValid() || url.scheme() != "http")
    {
        emit requestFailed(
            operation,
            0,
            "Invalid HTTP server URL."
        );

        return;
    }

    QNetworkRequest request(url);

    request.setRawHeader(
        "Accept",
        "application/json"
    );

    // Send asynchronous GET.

    QNetworkReply *reply =
            networkManager.get(request);

    // Process response when request finishes.

    connect(
        reply,
        &QNetworkReply::finished,
        this,
        [this, reply, operation]()
        {
            handleReply(reply, operation);
        }
    );
}

// ============================================================
// 8. SEND HTTP POST REQUEST
// ============================================================

void CMSRestClient::sendPost(
        const QString &endpoint,
        const QJsonObject &requestObject,
        const QString &operation)
{
    const QUrl url =
            serverUrl.resolved(
                QUrl(endpoint)
            );

    if (!url.isValid() || url.scheme() != "http")
    {
        emit requestFailed(
            operation,
            0,
            "Invalid HTTP server URL."
        );

        return;
    }

    QNetworkRequest request(url);

    // Configure JSON content type.

    request.setHeader(
        QNetworkRequest::ContentTypeHeader,
        "application/json"
    );

    request.setRawHeader(
        "Accept",
        "application/json"
    );

    // Convert QJsonObject to JSON bytes.

    const QByteArray jsonData =
            QJsonDocument(
                requestObject
            ).toJson(
                QJsonDocument::Compact
            );

    qDebug()
        << "[CLIENT] POST JSON:"
        << jsonData;

    // Send asynchronous POST.

    QNetworkReply *reply =
            networkManager.post(
                request,
                jsonData
            );

    // Process response after completion.

    connect(
        reply,
        &QNetworkReply::finished,
        this,
        [this, reply, operation]()
        {
            handleReply(reply, operation);
        }
    );
}

// ============================================================
// 9. HANDLE HTTP RESPONSE
// ============================================================

void CMSRestClient::handleReply(
        QNetworkReply *reply,
        const QString &operation)
{
    if (!reply)
        return;

    // Obtain the HTTP status code.

    const QVariant statusAttribute =
            reply->attribute(
                QNetworkRequest::HttpStatusCodeAttribute
            );

    const int httpStatus =
            statusAttribute.isValid()
                ? statusAttribute.toInt()
                : 0;

    // Read response before deleting QNetworkReply.

    const QByteArray responseData =
            reply->readAll();

    // ========================================================
    // CASE 1: NETWORK OR CONNECTION ERROR
    // ========================================================

    if (reply->error() != QNetworkReply::NoError)
    {
        const QString message =
                reply->errorString();

        qWarning()
            << "[CLIENT] Request failed:"
            << operation
            << "HTTP status:"
            << httpStatus
            << "Error:"
            << message;

        emit requestFailed(
            operation,
            httpStatus,
            message
        );

        reply->deleteLater();
        return;
    }

    // ========================================================
    // CASE 2: HTTP ERROR
    // ========================================================

    if (httpStatus < 200 || httpStatus >= 300)
    {
        const QString message =
                QString("HTTP %1: %2")
                .arg(httpStatus)
                .arg(QString::fromUtf8(responseData));

        emit requestFailed(
            operation,
            httpStatus,
            message
        );

        reply->deleteLater();
        return;
    }

    // ========================================================
    // CASE 3: PARSE JSON RESPONSE
    // ========================================================

    QJsonParseError parseError;

    const QJsonDocument responseDocument =
            QJsonDocument::fromJson(
                responseData,
                &parseError
            );

    if (parseError.error != QJsonParseError::NoError ||
        !responseDocument.isObject())
    {
        const QString message =
                QString("Invalid JSON response: %1")
                .arg(parseError.errorString());

        emit requestFailed(
            operation,
            httpStatus,
            message
        );

        reply->deleteLater();
        return;
    }

    const QJsonObject responseObject =
            responseDocument.object();

    // ========================================================
    // CASE 4: SUCCESSFUL JSON RESPONSE
    // ========================================================

    qDebug()
        << "[CLIENT] Response received:"
        << operation
        << "HTTP status:"
        << httpStatus;

    emit responseReceived(
        operation,
        httpStatus,
        responseObject
    );

    // QNetworkReply must be deleted safely.

    reply->deleteLater();
}
