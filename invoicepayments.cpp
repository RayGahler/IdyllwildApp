#include "mainidyll.h"
#include "firestore.h"

#include <ui_mainidyll.h>

#include <QJsonDocument>
#include <QNetworkReply>
#include <QNetworkRequest>

void MainIdyll::updatePublicInvoice(const QJsonObject &fields)
{
    publicInquiry.invoicePaymentId = Firestore::readStringField(fields, "invoicePaymentId");
    const auto cents = fields.value("invoiceAmountCents").toObject().value("integerValue").toString().toLongLong();
    publicInquiry.hasPayableInvoice = cents > 0 && !publicInquiry.invoicePaymentId.isEmpty();
    publicInquiry.stripeEnabled = fields.value("invoiceStripeReady").toObject().value("booleanValue").toBool();
}

void MainIdyll::enableStripePayments()
{
    if (!ui->enableStripePaymentsButton->isEnabled())
        return;

    const QString code = publicInquiry.code;
    const QString paymentId = publicInquiry.invoicePaymentId;
    const auto session = sessionGeneration;
    enablingStripePayments = true;
    updateInvoiceButtons();
    ui->statusbar->showMessage(tr("Enabling Stripe payments…"));

    auto request = Firestore::authorizedRequest(Firestore::stripeEnableUrl(), idToken);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    const QJsonObject body{{"code", code}, {"paymentId", paymentId}};
    auto *reply = network.post(request, QJsonDocument(body).toJson(QJsonDocument::Compact));
    connect(reply, &QNetworkReply::finished, this, [this, reply, code, paymentId, session] {
        reply->deleteLater();
        if (session != sessionGeneration)
            return;

        enablingStripePayments = false;
        const auto result = QJsonDocument::fromJson(reply->readAll()).object();
        if (reply->error() != QNetworkReply::NoError || !result.value("enabled").toBool()) {
            updateInvoiceButtons();
            showError(result.value("message").toString(tr("Stripe payments are unavailable. Please try again.")));
            return;
        }

        if (publicInquiry.code == code && publicInquiry.invoicePaymentId == paymentId)
            publicInquiry.stripeEnabled = true;
        updateInvoiceButtons();
        ui->statusbar->showMessage(tr("Stripe payments enabled for %1. Pay Now is available on the website.").arg(code), 7000);
        refreshCollection(QStringLiteral("publicInquiries"));
    });
}
