#include "mainidyll.h"
#include "firestore.h"
#include "repairstatus.h"

#include <ui_mainidyll.h>

#include <QJsonDocument>
#include <QLocale>
#include <QMessageBox>
#include <QNetworkReply>
#include <QNetworkRequest>

void MainIdyll::updatePublicInvoice(const QJsonObject &fields)
{
    const auto paymentId = Firestore::readStringField(fields, "invoicePaymentId");
    if (paymentId != publicInquiry.invoicePaymentId)
        publicInquiry.invoicePaid = false;
    publicInquiry.invoicePaymentId = paymentId;
    publicInquiry.invoiceNumber = Firestore::readStringField(fields, "invoiceNumber");
    publicInquiry.invoiceAmountCents = fields.value("invoiceAmountCents").toObject().value("integerValue").toString().toLongLong();
    publicInquiry.hasPayableInvoice = publicInquiry.invoiceAmountCents > 0 && !paymentId.isEmpty();
    publicInquiry.stripeEnabled = fields.value("invoiceStripeReady").toObject().value("booleanValue").toBool();
    if (!publicInquiry.hasPayableInvoice || publicInquiry.stripeEnabled || publicInquiry.invoicePaid ||
        RepairStatus::normalized(Firestore::readStringField(fields, "status")) != RepairStatus::done)
        return;

    const auto session = sessionGeneration;
    const auto revision = publicInquiry.revision;
    auto *reply = network.get(Firestore::authorizedRequest(Firestore::inquiryUrl("invoicePaymentChoices", paymentId), idToken));
    connect(reply, &QNetworkReply::finished, this, [this, reply, paymentId, session, revision] {
        reply->deleteLater();
        if (session != sessionGeneration || revision != publicInquiry.revision ||
            publicInquiry.invoicePaymentId != paymentId || reply->error() != QNetworkReply::NoError)
            return;
        const auto fields = QJsonDocument::fromJson(reply->readAll()).object().value("fields").toObject();
        publicInquiry.invoicePaid = Firestore::readStringField(fields, "status") == "approved" &&
            Firestore::readStringField(fields, "code") == publicInquiry.code;
        updateInvoiceButtons();
    });
}

void MainIdyll::enableStripePayments()
{
    if (!ui->enableStripePaymentsButton->isEnabled())
        return;

    const QString code = publicInquiry.code;
    const QString paymentId = publicInquiry.invoicePaymentId;
    const auto session = sessionGeneration;
    invoicePaymentInProgress = true;
    updateInquiryActions();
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

        invoicePaymentInProgress = false;
        const auto result = QJsonDocument::fromJson(reply->readAll()).object();
        if (reply->error() != QNetworkReply::NoError || !result.value("enabled").toBool()) {
            updateInquiryActions();
            showError(result.value("message").toString(tr("Stripe payments are unavailable. Please try again.")));
            return;
        }

        if (publicInquiry.code == code && publicInquiry.invoicePaymentId == paymentId)
            publicInquiry.stripeEnabled = true;
        updateInquiryActions();
        ui->statusbar->showMessage(tr("Stripe payments enabled for %1. Pay Now is available on the website.").arg(code), 7000);
        refreshCollection(QStringLiteral("publicInquiries"));
    });
}

void MainIdyll::recordOfflinePayment()
{
    if (!ui->recordOfflinePaymentButton->isEnabled())
        return;

    const auto code = publicInquiry.code;
    const auto paymentId = publicInquiry.invoicePaymentId;
    const auto number = publicInquiry.invoiceNumber;
    const auto cents = publicInquiry.invoiceAmountCents;
    const auto session = sessionGeneration;
    const auto revision = publicInquiry.revision;
    const QLocale usd(QLocale::English, QLocale::UnitedStates);
    auto *confirm = new QMessageBox(QMessageBox::Question, tr("Record payment received"),
        tr("Confirm that you received the full %1 for invoice %2 on inquiry %3. "
           "This marks the inquiry Done!, releases its PDF, and closes any unpaid Stripe checkout. "
           "Choose Cancel if it has not been paid yet.")
            .arg(usd.toCurrencyString(cents / 100.0), number, code),
        QMessageBox::Cancel, this);
    auto *cash = confirm->addButton(tr("Cash"), QMessageBox::AcceptRole);
    auto *store = confirm->addButton(tr("In-Store"), QMessageBox::AcceptRole);
    auto *zelle = confirm->addButton(tr("Zelle"), QMessageBox::AcceptRole);
    auto *other = confirm->addButton(tr("Other"), QMessageBox::AcceptRole);
    confirm->setDefaultButton(QMessageBox::Cancel);
    confirm->setAttribute(Qt::WA_DeleteOnClose);
    invoicePaymentInProgress = true;
    updateInquiryActions();
    connect(confirm, &QMessageBox::finished, this,
            [this, confirm, cash, store, zelle, other, code, paymentId, number, cents, session, revision] {
        if (session != sessionGeneration)
            return;
        const auto *clicked = confirm->clickedButton();
        if ((clicked != cash && clicked != store && clicked != zelle && clicked != other) ||
            revision != publicInquiry.revision || paymentId != publicInquiry.invoicePaymentId) {
            invoicePaymentInProgress = false;
            updateInquiryActions();
            return;
        }

        const auto method = clicked == cash ? QStringLiteral("cash")
            : clicked == store ? QStringLiteral("in-store")
            : clicked == zelle ? QStringLiteral("zelle") : QStringLiteral("other");
        const QJsonObject body{{"code", code}, {"paymentId", paymentId}, {"invoiceNumber", number},
                               {"amountCents", cents}, {"method", method}};
        auto request = Firestore::authorizedRequest(Firestore::recordOfflinePaymentUrl(), idToken);
        request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
        request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
        request.setTransferTimeout(45000);
        ui->statusbar->showMessage(tr("Recording offline payment for invoice %1…").arg(number));
        auto *reply = network.post(request, QJsonDocument(body).toJson(QJsonDocument::Compact));
        connect(reply, &QNetworkReply::finished, this, [this, reply, code, paymentId, number, session] {
            reply->deleteLater();
            if (session != sessionGeneration)
                return;
            invoicePaymentInProgress = false;
            const auto result = QJsonDocument::fromJson(reply->readAll()).object();
            if (reply->error() != QNetworkReply::NoError || !result.value("recorded").toBool()) {
                updateInquiryActions();
                showError(result.value("message").toString(tr("Could not confirm the payment. Refresh the inquiry and try again.")));
                return;
            }

            publicStatusByCode.insert(code, RepairStatus::done);
            if (publicInquiry.code == code && publicInquiry.invoicePaymentId == paymentId) {
                publicInquiry.invoicePaid = true;
                publicInquiry.stripeEnabled = false;
                ui->statusEdit->setCurrentText(RepairStatus::done);
            }
            updateInquiryActions();
            refreshCollection(QStringLiteral("publicInquiries"));
            ui->statusbar->showMessage(tr("Payment recorded for %1. The invoice PDF is available to the customer.").arg(number), 8000);
        });
    });
    confirm->open();
}
