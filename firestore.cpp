#include "firestore.h"

#include <QJsonDocument>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>

#include <algorithm>

namespace Firestore {

#ifdef IDYLLWILD_STRIPE_SANDBOX
const QString projectId = QStringLiteral("demo-idyllwild-stripe");
static const auto firestoreApi = QStringLiteral("http://127.0.0.1:8080/v1/");
#else
const QString projectId = QStringLiteral("idyllwild-e323e");
static const auto firestoreApi = QStringLiteral("https://firestore.googleapis.com/v1/");
#endif

QUrl signInUrl(const QString &apiKey)
{
#ifdef IDYLLWILD_STRIPE_SANDBOX
    Q_UNUSED(apiKey);
    return QUrl(QStringLiteral("http://127.0.0.1:9099/identitytoolkit.googleapis.com/v1/accounts:signInWithPassword?key=demo-key"));
#else
    return QUrl(QStringLiteral("https://identitytoolkit.googleapis.com/v1/accounts:signInWithPassword?key=%1").arg(apiKey));
#endif
}

QUrl tokenUrl()
{
#ifdef IDYLLWILD_STRIPE_SANDBOX
    return QUrl(QStringLiteral("http://127.0.0.1:9099/securetoken.googleapis.com/v1/token"));
#else
    return QUrl(QStringLiteral("https://securetoken.googleapis.com/v1/token"));
#endif
}

static QUrl stripeStaffUrl(const QString &action)
{
#ifdef IDYLLWILD_STRIPE_SANDBOX
    const auto base = QStringLiteral("http://127.0.0.1:4242/staff/");
#else
    const auto base = QStringLiteral("https://idyllwildelectronics.com/__stripe/staff/");
#endif
    return QUrl(base + action);
}

QUrl stripeEnableUrl()
{
    return stripeStaffUrl(QStringLiteral("enable"));
}

QUrl stripeDisableUrl()
{
    return stripeStaffUrl(QStringLiteral("disable"));
}

QUrl recordOfflinePaymentUrl()
{
    return stripeStaffUrl(QStringLiteral("record-offline-payment"));
}

QString documentsPath()
{
    return QStringLiteral("projects/%1/databases/(default)/documents").arg(projectId);
}

QJsonObject createInquiryWrite(const QString &collection, const QString &code,
                               const QJsonObject &fields)
{
    const QString name = QStringLiteral("%1/%2/%3").arg(documentsPath(), collection, code);
    return {
        {"update", QJsonObject{{"name", name}, {"fields", fields}}},
        {"currentDocument", QJsonObject{{"exists", false}}}
    };
}

QNetworkRequest authorizedRequest(const QUrl &url, const QString &idToken)
{
    QNetworkRequest request(url);
    request.setRawHeader("Authorization", "Bearer " + idToken.toUtf8());
    request.setTransferTimeout(15000);
    return request;
}

QNetworkReply *commitWrites(QNetworkAccessManager &network, const QString &idToken,
                            const QJsonArray &writes)
{
    auto request = authorizedRequest(QUrl(firestoreApi + documentsPath() + QStringLiteral(":commit")), idToken);
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    return network.post(request, QJsonDocument(QJsonObject{{"writes", writes}}).toJson(QJsonDocument::Compact));
}

QUrl inquiryUrl(const QString &collection, const QString &code)
{
    return QUrl(firestoreApi + QStringLiteral("%1/%2/%3")
                    .arg(documentsPath(), collection, QString::fromLatin1(QUrl::toPercentEncoding(code))));
}

QUrl inquiryCollectionUrl(const QString &collection)
{
    return QUrl(firestoreApi + QStringLiteral("%1/%2").arg(documentsPath(), collection));
}

QDateTime inquiryReceivedAt(const QJsonObject &document)
{
    const auto fields = document.value("fields").toObject();
    for (const auto *name : {"receivedAt", "submittedAt", "createdAt"}) {
        const auto value = fields.value(QLatin1String(name)).toObject();
        const auto timestamp = QDateTime::fromString(
            value.value("timestampValue").toString(value.value("stringValue").toString()), Qt::ISODate);
        if (timestamp.isValid())
            return timestamp;
    }
    return QDateTime::fromString(document.value("createTime").toString(), Qt::ISODate);
}

QList<QJsonObject> newestInquiriesFirst(const QJsonArray &documents)
{
    struct DatedInquiry {
        QJsonObject document;
        QDateTime receivedAt;
    };
    QList<DatedInquiry> dated;
    for (const auto &entry : documents) {
        const auto document = entry.toObject();
        dated.append(DatedInquiry{document, inquiryReceivedAt(document)});
    }
    std::stable_sort(dated.begin(), dated.end(), [](const auto &left, const auto &right) {
        if (left.receivedAt.isValid() != right.receivedAt.isValid())
            return left.receivedAt.isValid();
        return left.receivedAt > right.receivedAt;
    });

    QList<QJsonObject> sorted;
    sorted.reserve(dated.size());
    for (const auto &entry : dated)
        sorted.append(entry.document);
    return sorted;
}

QJsonValue stringField(const QString &value)
{
    return QJsonObject{{"stringValue", value}};
}

QString readStringField(const QJsonObject &fields, const QString &name)
{
    return fields.value(name).toObject().value("stringValue").toString();
}

bool isNotFound(const QNetworkReply *reply, const QJsonObject &response)
{
    return reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() == 404
           || response.value("error").toObject().value("status").toString() == "NOT_FOUND";
}

QString firestoreError(const QJsonObject &error, const QString &fallback)
{
    const QString message = error.value("message").toString(fallback);
    const QString status = error.value("status").toString();
    return status.isEmpty() ? message : QStringLiteral("%1 — %2").arg(status, message);
}

QJsonObject firestoreFields(const QJsonObject &fields)
{
    QJsonObject result;
    for (auto it = fields.begin(); it != fields.end(); ++it)
        result.insert(it.key(), stringField(it.value().toString()));
    return result;
}
}
