#ifndef INVOICE_H
#define INVOICE_H

#include <QByteArray>
#include <QDateTime>
#include <QJsonObject>
#include <QString>
#include <QUrl>

#include <functional>
#include <optional>

class QWidget;

struct GeneratedInvoice
{
    QString number;
    QByteArray pdf;
    qint64 amountDueCents = 0;
};

QUrl customerInvoiceUrl(const QString &inquiryCode, const QString &invoiceNumber,
                        const QString &paymentMethod = {});

void openInvoiceEditor(QWidget *parent, const QString &inquiryCode, const QJsonObject &privateFields,
                       std::function<void(std::optional<GeneratedInvoice>)> finished);

#ifdef Q_OS_MACOS
struct ICloudInvoiceLink
{
    QUrl url;
    QDateTime expiresAt;
    QString error;
};

ICloudInvoiceLink publishMacInvoice(const QString &code, const QString &number,
                                    const QByteArray &pdfBytes);
#endif

#endif
