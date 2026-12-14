
#include <QCoreApplication>
#include <QTimer>
#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonDocument>
#include <QUrl>
#include <QString>
#include <QList>

#include <algorithm>
#include <cmath>

#include "cmsphysicssimulatormodel.h"
#include "cmsjsonprocessor.h"
#include "cmsparameterdata.h"
#include "cmsfaultsimulator.h"
#include "cmshttpserver.h"
#include "cmsrestclient.h"

// ============================================================
// 1. FAULT TEST CONFIGURATION
// ============================================================

static const QString FAULT_MODULE =
        "psu_health_status";

static const QString FAULT_PARAMETER =
        "spl_current";

static const QString FAULT_DIRECTION =
        "OVER";

static const double FAULT_AFTER_SECONDS = 30.0;

static const double TOTAL_SIMULATION_SECONDS = 45.0;

static const int SIMULATION_INTERVAL_MS = 1000;

static const double FAULT_MARGIN_FRACTION = 0.10;

static const QString THRESHOLD_FILE =
        "cmsparameter_threshold.json";

static const QString OUTPUT_FILE =
        "cms_latest_output.json";

static const QString SCENARIO_ID =
        "CMS_PROGRESSIVE_FAULT_001";


// ============================================================
// 2. POWER LIMITS FOR SIMULATION TESTING
// ============================================================

// TEMPORARY TEST ASSUMPTIONS:
//
// NORMAL: 80% to 120% of nominal power
// FAULTY: below 70% or above 130%
//
// Replace with approved engineering limits
// before using for equipment assessment.

static const double POWER_OPERATING_MIN_FACTOR = 0.80;
static const double POWER_OPERATING_MAX_FACTOR = 1.20;

static const double POWER_FAULT_MIN_FACTOR = 0.70;
static const double POWER_FAULT_MAX_FACTOR = 1.30;


// ============================================================
// 3. ELECTRICAL CHANNEL DEFINITIONS
// ============================================================

struct PowerChannelDefinition
{
    const char *moduleName;
    const char *channelName;
    const char *voltageParameter;
    const char *currentParameter;
    const char *statePrefix;
};

static const PowerChannelDefinition powerChannels[] =
{
    // PSU: 7 channels

    {"psu_health_status",
     "RDP",
     "rdp_voltage",
     "rdp_current",
     "rdp"},

    {"psu_health_status",
     "TX/RX",
     "txrx_voltage",
     "txrx_current",
     "txrx"},

    {"psu_health_status",
     "SPA",
     "spa_voltage",
     "spa_current",
     "spa"},

    {"psu_health_status",
     "SPL",
     "spl_voltage",
     "spl_current",
     "spl"},

    {"psu_health_status",
     "GPS",
     "gps_voltage",
     "gps_current",
     "gps"},

    {"psu_health_status",
     "WGML",
     "wgml_voltage",
     "wgml_current",
     "wgml"},

    {"psu_health_status",
     "WGMA",
     "wgma_voltage",
     "wgma_current",
     "wgma"},

    // IFF: 5 channels

    {"power_supply_status_iff",
     "IFF +12V",
     "psc_12v_mon_sts",
     "psc_12v_curr_sts",
     "iff_plus12v"},

    {"power_supply_status_iff",
     "IFF -12V",
     "psc_minus_12v_mon_sts",
     "psc_minus_12v_curr_sts",
     "iff_minus12v"},

    {"power_supply_status_iff",
     "IFF +48V",
     "psc_48v_mon_sts",
     "psc_48v_curr_sts",
     "iff_plus48v"},

    {"power_supply_status_iff",
     "IFF -48V",
     "psc_minus_48v_mon_sts",
     "psc_minus_48v_curr_sts",
     "iff_minus48v"},

    {"power_supply_status_iff",
     "IFF +5V",
     "psc_5v_mon_sts",
     "psc_5v_curr_sts",
     "iff_plus5v"}
};


// ============================================================
// 4. POWER FAULT ASSESSMENT STRUCTURE
// ============================================================

struct PowerFaultAssessment
{
    QString moduleName;
    QString channelName;
    QString parameterName;

    double power;
    double nominalPower;

    double operatingMin;
    double operatingMax;

    double faultMin;
    double faultMax;

    QString healthStatus;
    QString faultType;
};


// ============================================================
// 5. FIND THRESHOLD CONFIGURATION FILE
// ============================================================

QString findConfigurationFile(
        const QString &fileName)
{
    const QString workingPath =
            QDir::current().absoluteFilePath(fileName);

    if (QFileInfo::exists(workingPath))
    {
        return workingPath;
    }

    const QString executablePath =
            QDir(QCoreApplication::applicationDirPath())
            .absoluteFilePath(fileName);

    if (QFileInfo::exists(executablePath))
    {
        return executablePath;
    }

    return QString();
}


// ============================================================
// 6. EVALUATE ONE ELECTRICAL CHANNEL POWER FAULT
// ============================================================

bool evaluatePowerFault(
        const CMSPhysicsSimulatorModel &model,
        const PowerChannelDefinition &channel,
        PowerFaultAssessment &assessment)
{
    const QString module =
            QString::fromLatin1(channel.moduleName);

    const QString voltageName =
            QString::fromLatin1(channel.voltageParameter);

    const QString currentName =
            QString::fromLatin1(channel.currentParameter);

    const QString prefix =
            QString::fromLatin1(channel.statePrefix);

    const QString powerName =
            prefix + "_electrical_power";

    // --------------------------------------------------------
    // STEP A: GET CALCULATED ELECTRICAL POWER
    // --------------------------------------------------------

    double calculatedPower = 0.0;

    if (!model.getCalculatedValue(
            module,
            powerName,
            calculatedPower))
    {
        return false;
    }

    if (!std::isfinite(calculatedPower))
    {
        return false;
    }

    // --------------------------------------------------------
    // STEP B: GET NOMINAL VOLTAGE AND CURRENT
    // --------------------------------------------------------

    const CMSParameterRegistry &registry =
            model.getRegistry();

    if (!registry.contains(module, voltageName) ||
        !registry.contains(module, currentName))
    {
        return false;
    }

    const CMSParameterInfo voltageInfo =
            registry.getParameterInfo(
                module,
                voltageName);

    const CMSParameterInfo currentInfo =
            registry.getParameterInfo(
                module,
                currentName);

    const double nominalPower =
            std::fabs(
                voltageInfo.nominal *
                currentInfo.nominal
            );

    if (!std::isfinite(nominalPower) ||
        nominalPower <= 0.0)
    {
        return false;
    }

    // --------------------------------------------------------
    // STEP C: CALCULATE TEST POWER LIMITS
    // --------------------------------------------------------

    assessment.moduleName = module;

    assessment.channelName =
            QString::fromLatin1(channel.channelName);

    assessment.parameterName = powerName;

    assessment.power = calculatedPower;
    assessment.nominalPower = nominalPower;

    assessment.operatingMin =
            nominalPower * POWER_OPERATING_MIN_FACTOR;

    assessment.operatingMax =
            nominalPower * POWER_OPERATING_MAX_FACTOR;

    assessment.faultMin =
            nominalPower * POWER_FAULT_MIN_FACTOR;

    assessment.faultMax =
            nominalPower * POWER_FAULT_MAX_FACTOR;

    // --------------------------------------------------------
    // STEP D: CLASSIFY THE POWER
    // --------------------------------------------------------

    assessment.healthStatus = "NORMAL";
    assessment.faultType = "NORMAL LOAD";

    if (calculatedPower < assessment.operatingMin)
    {
        assessment.faultType = "UNDERLOAD";

        if (calculatedPower < assessment.faultMin)
        {
            assessment.healthStatus = "FAULTY";
        }
        else
        {
            assessment.healthStatus = "DEGRADED";
        }
    }
    else if (calculatedPower > assessment.operatingMax)
    {
        assessment.faultType = "OVERLOAD";

        if (calculatedPower > assessment.faultMax)
        {
            assessment.healthStatus = "FAULTY";
        }
        else
        {
            assessment.healthStatus = "DEGRADED";
        }
    }

    return true;
}


// ============================================================
// 7. PRINT ONE CALCULATED PARAMETER
// ============================================================

void printCalculatedParameter(
        const CMSPhysicsSimulatorModel &model,
        const QString &moduleName,
        const QString &parameterName,
        const QString &unit)
{
    double value = 0.0;

    if (!model.getCalculatedValue(
            moduleName,
            parameterName,
            value))
    {
        return;
    }

    qDebug().noquote()
        << parameterName + ":"
        << QString::number(value, 'f', 5)
        << unit;
}


// ============================================================
// 8. PRINT SELECTED CHANNEL AND ITS POWER FAULT
// ============================================================

void printSelectedElectricalChannel(
        const CMSPhysicsSimulatorModel &model)
{
    for (const PowerChannelDefinition &channel : powerChannels)
    {
        const QString module =
                QString::fromLatin1(channel.moduleName);

        const QString voltageName =
                QString::fromLatin1(channel.voltageParameter);

        const QString currentName =
                QString::fromLatin1(channel.currentParameter);

        if (module != FAULT_MODULE)
        {
            continue;
        }

        if (FAULT_PARAMETER != voltageName &&
            FAULT_PARAMETER != currentName)
        {
            continue;
        }

        const QString prefix =
                QString::fromLatin1(channel.statePrefix);

        qDebug().noquote()
            << "\nDEPENDENT ELECTRICAL PARAMETERS";

        printCalculatedParameter(
            model, module, voltageName, "V");

        printCalculatedParameter(
            model, module, currentName, "A");

        printCalculatedParameter(
            model, module,
            prefix + "_electrical_power", "W");

        printCalculatedParameter(
            model, module,
            prefix + "_internal_power_loss", "W");

        printCalculatedParameter(
            model, module,
            prefix + "_load_resistance", "Ohm");

        printCalculatedParameter(
            model, module,
            prefix + "_component_temperature", "C");

        // ----------------------------------------------------
        // NEW: POWER FAULT DETECTION
        // ----------------------------------------------------

        PowerFaultAssessment powerAssessment;

        if (evaluatePowerFault(
                model,
                channel,
                powerAssessment))
        {
            qDebug().noquote()
                << "\nPOWER FAULT ASSESSMENT";

            qDebug().noquote()
                << "Channel:"
                << powerAssessment.channelName;

            qDebug().noquote()
                << "Nominal Power:"
                << powerAssessment.nominalPower
                << "W";

            qDebug().noquote()
                << "Calculated Power:"
                << powerAssessment.power
                << "W";

            qDebug().noquote()
                << "Power Operating Range:"
                << powerAssessment.operatingMin
                << "to"
                << powerAssessment.operatingMax
                << "W";

            qDebug().noquote()
                << "Power Fault Thresholds:"
                << powerAssessment.faultMin
                << "to"
                << powerAssessment.faultMax
                << "W";

            qDebug().noquote()
                << "Power Health:"
                << powerAssessment.healthStatus;

            qDebug().noquote()
                << "Power Fault Type:"
                << powerAssessment.faultType;
        }

        return;
    }
}


// ============================================================
// 9. CREATE POWER FAULT ASSESSMENTS FOR JSON
// ============================================================

QJsonArray createPowerAssessments(
        const CMSPhysicsSimulatorModel &model)
{
    QJsonArray results;

    // Evaluate all 12 electrical channels.

    for (const PowerChannelDefinition &channel : powerChannels)
    {
        PowerFaultAssessment assessment;

        if (!evaluatePowerFault(
                model,
                channel,
                assessment))
        {
            continue;
        }

        QJsonObject object;

        object.insert(
            "module",
            assessment.moduleName);

        object.insert(
            "channel",
            assessment.channelName);

        object.insert(
            "parameter",
            assessment.parameterName);

        object.insert(
            "current_value",
            assessment.power);

        object.insert(
            "nominal_power",
            assessment.nominalPower);

        object.insert(
            "operating_min",
            assessment.operatingMin);

        object.insert(
            "operating_max",
            assessment.operatingMax);

        object.insert(
            "fault_min",
            assessment.faultMin);

        object.insert(
            "fault_max",
            assessment.faultMax);

        object.insert(
            "health_status",
            assessment.healthStatus);

        object.insert(
            "fault_type",
            assessment.faultType);

        results.append(object);
    }

    return results;
}


// ============================================================
// 10. DETERMINE HEALTH INCLUDING POWER ASSESSMENTS
// ============================================================

QString getHealthIncludingPower(
        const CMSPhysicsSimulatorModel &model,
        const QJsonArray &powerAssessments)
{
    QString overallHealth =
            healthStateToString(
                model.getSystemHealthState()).toUpper();

    for (const QJsonValue &value : powerAssessments)
    {
        const QString powerHealth =
                value.toObject()
                .value("health_status")
                .toString();

        if (powerHealth == "FAULTY")
        {
            return "FAULTY";
        }

        if (powerHealth == "DEGRADED" &&
            overallHealth == "NORMAL")
        {
            overallHealth = "DEGRADED";
        }
    }

    return overallHealth;
}


// ============================================================
// 11. PRINT SIMULATION STATUS
// ============================================================


void printSimulationState(
        const CMSPhysicsSimulatorModel &model)
{
    qDebug().noquote()
        << "\n==========================================";

    qDebug().noquote()
        << "SIMULATION TIME:"
        << QString::number(
            model.getSimulationTime(), 'f', 2)
        << "seconds";

    qDebug().noquote()
        << "==========================================";

    // ========================================================
    // 1. PRINT THE PARAMETER SELECTED FOR FAULT INJECTION
    // ========================================================

    CMSParameterFaultStatus selectedStatus;

    if (model.evaluateParameterFault(
            FAULT_MODULE,
            FAULT_PARAMETER,
            selectedStatus))
    {
        qDebug().noquote()
            << "\nSELECTED FAULT PARAMETER";

        qDebug().noquote()
            << "Parameter:"
            << selectedStatus.parameterName;

        qDebug().noquote()
            << "Current Value:"
            << QString::number(
                selectedStatus.value, 'f', 5)
            << selectedStatus.unit;

        qDebug().noquote()
            << "Health Status:"
            << healthStateToString(
                selectedStatus.state).toUpper();

        qDebug().noquote()
            << "Fault Type:"
            << selectedStatus.faultType.toUpper();

        qDebug().noquote()
            << "Message:"
            << selectedStatus.message;
    }

    // ========================================================
    // 2. PRINT RELATED ELECTRICAL PARAMETERS
    // ========================================================

    printSelectedElectricalChannel(model);

    // ========================================================
    // 3. GET HEALTH STATUS OF ALL REGISTERED PARAMETERS
    // ========================================================

    const QList<CMSParameterFaultStatus> statuses =
            model.evaluateAllFaults();

    int normalCount = 0;
    int degradedCount = 0;
    int faultyCount = 0;

    // ========================================================
    // 4. COUNT ALL HEALTH STATES
    // ========================================================

    for (const CMSParameterFaultStatus &item : statuses)
    {
        switch (item.state)
        {
        case CMSHealthState::Normal:
            ++normalCount;
            break;

        case CMSHealthState::Degraded:
            ++degradedCount;
            break;

        case CMSHealthState::Faulty:
            ++faultyCount;
            break;
        }
    }

    // ========================================================
    // 5. PRINT HEALTH SUMMARY
    // ========================================================

    qDebug().noquote()
        << "\n==========================================";

    qDebug().noquote()
        << "REGISTERED PARAMETER HEALTH SUMMARY";

    qDebug().noquote()
        << "==========================================";

    qDebug() << "NORMAL:" << normalCount;
    qDebug() << "DEGRADED:" << degradedCount;
    qDebug() << "FAULTY:" << faultyCount;

    // ========================================================
    // 6. PRINT ALL FAULTY PARAMETERS
    // ========================================================

    qDebug().noquote()
        << "\n========== FAULTY PARAMETERS ==========";

    int faultNumber = 0;

    for (const CMSParameterFaultStatus &item : statuses)
    {
        if (item.state != CMSHealthState::Faulty)
        {
            continue;
        }

        ++faultNumber;

        qDebug().noquote()
            << "\nFAULT NUMBER:" << faultNumber;

        qDebug().noquote()
            << "Module:" << item.moduleName;

        qDebug().noquote()
            << "Parameter:" << item.parameterName;

        qDebug().noquote()
            << "Value:"
            << QString::number(item.value, 'f', 5)
            << item.unit;

        qDebug().noquote()
            << "Health: FAULTY";

        qDebug().noquote()
            << "Fault Type:"
            << item.faultType.toUpper();

        qDebug().noquote()
            << "Message:"
            << item.message;
    }

    if (faultNumber == 0)
    {
        qDebug().noquote()
            << "No faulty registered parameters.";
    }

    // ========================================================
    // 7. PRINT ALL DEGRADED PARAMETERS
    // ========================================================

    qDebug().noquote()
        << "\n========== DEGRADED PARAMETERS ==========";

    int degradedNumber = 0;

    for (const CMSParameterFaultStatus &item : statuses)
    {
        if (item.state != CMSHealthState::Degraded)
        {
            continue;
        }

        ++degradedNumber;

        qDebug().noquote()
            << "\nWARNING NUMBER:" << degradedNumber;

        qDebug().noquote()
            << "Module:" << item.moduleName;

        qDebug().noquote()
            << "Parameter:" << item.parameterName;

        qDebug().noquote()
            << "Value:"
            << QString::number(item.value, 'f', 5)
            << item.unit;

        qDebug().noquote()
            << "Health: DEGRADED";

        qDebug().noquote()
            << "Warning Type:"
            << item.faultType.toUpper();

        qDebug().noquote()
            << "Message:"
            << item.message;
    }

    if (degradedNumber == 0)
    {
        qDebug().noquote()
            << "No degraded registered parameters.";
    }

    // ========================================================
    // 8. PRINT ALL ABNORMAL POWER ASSESSMENTS
    // ========================================================

    const QJsonArray powerAssessments =
            createPowerAssessments(model);

    qDebug().noquote()
        << "\n========== POWER WARNINGS / FAULTS ==========";

    int abnormalPowerCount = 0;

    for (const QJsonValue &value : powerAssessments)
    {
        const QJsonObject object = value.toObject();

        const QString powerHealth =
                object.value("health_status").toString();

        if (powerHealth == "NORMAL")
        {
            continue;
        }

        ++abnormalPowerCount;

        qDebug().noquote()
            << "\nPower Channel:"
            << object.value("channel").toString();

        qDebug().noquote()
            << "Power Parameter:"
            << object.value("parameter").toString();

        qDebug().noquote()
            << "Power:"
            << object.value("current_value").toDouble()
            << "W";

        qDebug().noquote()
            << "Health:" << powerHealth;

        qDebug().noquote()
            << "Fault Type:"
            << object.value("fault_type").toString();
    }

    if (abnormalPowerCount == 0)
    {
        qDebug().noquote()
            << "No abnormal calculated power values.";
    }

    // ========================================================
    // 9. PRINT OVERALL HEALTH
    // ========================================================

    qDebug().noquote()
        << "\n==========================================";

    qDebug().noquote()
        << "OVERALL SYSTEM HEALTH:"
        << getHealthIncludingPower(
            model, powerAssessments);

    qDebug().noquote()
        << "==========================================\n";
}



// ============================================================
// 12. WRITE OUTPUT JSON
// ============================================================

bool writeLatestOutput(
        const CMSPhysicsSimulatorModel &model,
        const CMSJsonProcessor &jsonProcessor,
        const QString &filePath)
{
    // Use the SAME final JSON format as the REST server.
    // This keeps the original console simulation available,
    // but avoids older duplicated records and unit fields.
    const QString messageId =
            QString("SIM_TIME_%1")
                .arg(QString::number(
                    model.getSimulationTime(), 'f', 2));

    const QJsonObject output =
            jsonProcessor.createOutput(
                model, messageId, SCENARIO_ID);

    QString errorMessage;
    if (!jsonProcessor.writeJsonFile(
            filePath, output, &errorMessage))
    {
        qCritical() << "JSON writing failed:"
                    << errorMessage;
        return false;
    }

    qDebug() << "JSON updated:" << filePath;
    return true;
}


// ============================================================
// 13. REST CLIENT COMMAND-LINE MODE
// ============================================================

static void printRestClientUsage()
{
    qInfo().noquote()
        << "\nCMS REST CLIENT - COMMANDS\n"
        << "  --client health\n"
        << "  --client status\n"
        << "  --client watch\n"
        << "  --client update <module> <parameter> <value>\n"
        << "  --client fault <module> <parameter> <OVER|UNDER|OPTIMAL> <seconds>\n"
        << "\nExamples:\n"
        << "  --client health\n"
        << "  --client fault psu_health_status spl_current OVER 30\n"
        << "  --client fault psu_health_status spl_current OPTIMAL 20\n"
        << "  --client update psu_health_status rdp_voltage 5.5\n"
        << "  --client watch\n";
}

static int runRestClient(QCoreApplication &application)
{
    const QStringList args = application.arguments();
    const int index = args.indexOf("--client");
    const QString action = args.value(index + 1).toLower();

    if (action.isEmpty() || action == "help")
    {
        printRestClientUsage();
        return 0;
    }

    const bool validAction =
            action == "health" ||
            action == "status" ||
            action == "watch" ||
            action == "update" ||
            action == "fault";

    if (!validAction)
    {
        qCritical() << "Unknown client command:" << action;
        printRestClientUsage();
        return 1;
    }

    QString moduleName;
    QString parameterName;
    QString direction;
    double numericValue = 0.0;

    if (action == "update")
    {
        if (args.size() < index + 5)
        {
            printRestClientUsage();
            return 1;
        }

        moduleName = args.value(index + 2);
        parameterName = args.value(index + 3);
        bool ok = false;
        numericValue = args.value(index + 4).toDouble(&ok);

        if (moduleName.isEmpty() || parameterName.isEmpty() ||
            !ok || !std::isfinite(numericValue))
        {
            qCritical() << "Invalid parameter update command.";
            return 1;
        }
    }

    if (action == "fault")
    {
        if (args.size() < index + 6)
        {
            printRestClientUsage();
            return 1;
        }

        moduleName = args.value(index + 2);
        parameterName = args.value(index + 3);
        direction = args.value(index + 4).trimmed().toUpper();

        bool ok = false;
        numericValue = args.value(index + 5).toDouble(&ok);

        if (moduleName.isEmpty() || parameterName.isEmpty() ||
            (direction != "OVER" && direction != "UNDER" &&
             direction != "OPTIMAL") ||
            !ok || !std::isfinite(numericValue) ||
            numericValue < 0.0)
        {
            qCritical() << "Invalid fault command.";
            return 1;
        }
    }

    CMSRestClient client(QUrl("http://127.0.0.1:8080"));
    QTimer watchTimer;
    watchTimer.setInterval(1000);

    QObject::connect(
        &client,
        &CMSRestClient::responseReceived,
        &application,
        [&](const QString &operation,
            int httpStatus,
            const QJsonObject &response)
        {
            if (action == "watch")
            {
                // Compact output once per second.
                qInfo().noquote()
                    << QString("Time: %1 s | Overall: %2 | Registered: %3 | Calculated: %4")
                        .arg(response.value("simulation_time_seconds").toDouble())
                        .arg(response.value("overall_status").toString())
                        .arg(response.value("parameter_count").toInt())
                        .arg(response.value("calculated_parameter_count").toInt());
                return;
            }

            qInfo() << "Response:" << operation
                    << "HTTP:" << httpStatus;
            qInfo().noquote() << QString::fromUtf8(
                QJsonDocument(response).toJson(QJsonDocument::Indented));

            application.quit();
        }
    );

    QObject::connect(
        &client,
        &CMSRestClient::requestFailed,
        &application,
        [&](const QString &operation,
            int httpStatus,
            const QString &message)
        {
            qCritical().noquote()
                << QString("%1 failed (HTTP %2): %3")
                    .arg(operation)
                    .arg(httpStatus)
                    .arg(message);
            watchTimer.stop();
            application.exit(1);
        }
    );

    // Start requests after the Qt event loop has begun.
    QTimer::singleShot(0, &application, [&]()
    {
        if (action == "health")
        {
            client.getHealth();
        }
        else if (action == "status")
        {
            client.getStatus();
        }
        else if (action == "update")
        {
            client.sendParameterUpdate(
                moduleName, parameterName, numericValue);
        }
        else if (action == "fault")
        {
            client.sendFaultCommand(
                moduleName, parameterName,
                direction, numericValue);
        }
        else if (action == "watch")
        {
            QObject::connect(
                &watchTimer,
                &QTimer::timeout,
                &application,
                [&client]() { client.getStatus(); }
            );
            client.getStatus();
            watchTimer.start();
        }
    });

    return application.exec();
}


// ============================================================
// 13. MAIN FUNCTION
// ============================================================

int main(int argc, char *argv[])
{
    QCoreApplication application(argc, argv);

    // ========================================================
    // REST SERVER MODE
    // ========================================================

    if (application.arguments().contains("--server"))
    {
        CMSHttpServer httpServer;

        if (!httpServer.startServer(8080))
        {
            qCritical() << "Failed to start CMS REST Server.";
            return 1;
        }

        qDebug() << "CMS REST Server is ready.";

        return application.exec();
    }

    // REST CLIENT MODE: send GET/POST requests to the server.
    if (application.arguments().contains("--client"))
    {
        return runRestClient(application);
    }

    qDebug().noquote()
        << "\nCMS PHYSICS SIMULATION MODEL";

    qDebug().noquote()
        << "ELECTRICAL POWER FAULT TEST\n";

    CMSPhysicsSimulatorModel model;
    CMSJsonProcessor jsonProcessor;

    // --------------------------------------------------------
    // LOAD THRESHOLDS
    // --------------------------------------------------------

    const QString thresholdPath =
            findConfigurationFile(
                THRESHOLD_FILE);

    if (thresholdPath.isEmpty())
    {
        qWarning()
            << "Threshold JSON not found."
            << "Using registry defaults.";
    }
    else if (!model.loadThresholdsFromJson(thresholdPath))
    {
        qCritical()
            << "Failed to load threshold JSON.";

        return 1;
    }

    // --------------------------------------------------------
    // VERIFY REGISTERED PARAMETERS
    // --------------------------------------------------------

    if (model.getRegistry().parameterCount() != 28)
    {
        qCritical()
            << "Expected 28 registered parameters.";

        return 1;
    }

    // --------------------------------------------------------
    // INITIALIZE NOMINAL VALUES
    // --------------------------------------------------------

    if (!model.initializeNominalValues())
    {
        qCritical()
            << "Nominal initialization failed.";

        return 1;
    }

    // --------------------------------------------------------
    // CHECK FAULT SETTINGS
    // --------------------------------------------------------

    if (!model.getRegistry().contains(
            FAULT_MODULE, FAULT_PARAMETER))
    {
        qCritical()
            << "Parameter not registered:"
            << FAULT_MODULE
            << FAULT_PARAMETER;

        return 1;
    }

    if (SIMULATION_INTERVAL_MS <= 0 ||
        !std::isfinite(FAULT_AFTER_SECONDS) ||
        !std::isfinite(TOTAL_SIMULATION_SECONDS) ||
        FAULT_AFTER_SECONDS <= 0.0 ||
        TOTAL_SIMULATION_SECONDS <= 0.0 ||
        TOTAL_SIMULATION_SECONDS < FAULT_AFTER_SECONDS)
    {
        qCritical()
            << "Invalid simulation time settings.";

        return 1;
    }

    // --------------------------------------------------------
    // SCHEDULE PROGRESSIVE FAULT
    // --------------------------------------------------------

    if (!model.scheduleProgressiveFault(
            FAULT_MODULE,
            FAULT_PARAMETER,
            FAULT_DIRECTION,
            FAULT_AFTER_SECONDS,
            FAULT_MARGIN_FRACTION))
    {
        qCritical()
            << "Fault scheduling failed.";

        return 1;
    }

    qDebug() << "Selected Module:" << FAULT_MODULE;
    qDebug() << "Selected Parameter:" << FAULT_PARAMETER;
    qDebug() << "Fault Direction:" << FAULT_DIRECTION;
    qDebug() << "Fault After:" << FAULT_AFTER_SECONDS;
    qDebug() << "Simulation Duration:"
             << TOTAL_SIMULATION_SECONDS;

    // --------------------------------------------------------
    // OUTPUT FILE
    // --------------------------------------------------------

    const QString outputPath =
            QDir::current().absoluteFilePath(
                OUTPUT_FILE);

    // --------------------------------------------------------
    // PRINT INITIAL STATE
    // --------------------------------------------------------

    if (!model.advanceTime(0.0))
    {
        qCritical() << "Initial simulation step failed.";
        return 1;
    }

    printSimulationState(model);

    if (!writeLatestOutput(
            model, jsonProcessor, outputPath))
    {
        return 1;
    }

    // --------------------------------------------------------
    // START SIMULATION TIMER
    // --------------------------------------------------------

    QTimer simulationTimer;
    simulationTimer.setTimerType(Qt::PreciseTimer);

    QObject::connect(
        &simulationTimer,
        &QTimer::timeout,
        &application,
        [&]()
        {
            const double remainingSeconds =
                    TOTAL_SIMULATION_SECONDS -
                    model.getSimulationTime();

            if (remainingSeconds <= 1e-9)
            {
                simulationTimer.stop();
                application.quit();
                return;
            }

            const double timeStep =
                    std::min(
                        SIMULATION_INTERVAL_MS / 1000.0,
                        remainingSeconds);

            if (!model.advanceTime(timeStep))
            {
                qCritical()
                    << "Simulation advancement failed.";

                simulationTimer.stop();
                application.exit(1);
                return;
            }

            printSimulationState(model);

            if (!writeLatestOutput(
                    model,
                    jsonProcessor,
                    outputPath))
            {
                simulationTimer.stop();
                application.exit(1);
                return;
            }

            if (model.getSimulationTime() >=
                TOTAL_SIMULATION_SECONDS - 1e-9)
            {
                simulationTimer.stop();

                qDebug().noquote()
                    << "\nSIMULATION COMPLETED";

                application.quit();
            }
        }
    );

    simulationTimer.start(
        SIMULATION_INTERVAL_MS);

    return application.exec();
}
