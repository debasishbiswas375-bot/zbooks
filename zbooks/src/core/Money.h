#pragma once
#include <QRegularExpression>
#include <QString>
#include "core/Models.h"

namespace core {

// 1234567.89 rupees -> "12,34,567.89" (Indian digit grouping). Input is whole paise.
inline QString formatRupees(Paise p) {
    const bool neg = p < 0;
    const quint64 a = neg ? quint64(-(p + 1)) + 1 : quint64(p);
    QString r = QString::number(a / 100);
    if (r.size() > 3) {
        const QString last3 = r.right(3);
        QString rest = r.left(r.size() - 3), out;
        while (rest.size() > 2) { out = "," + rest.right(2) + out; rest.chop(2); }
        r = rest + out + "," + last3;
    }
    return QString("%1%2.%3").arg(QString(neg ? "-" : ""), r).arg(a % 100, 2, 10, QChar('0'));
}

// Signed balance (Dr positive, Cr negative) -> "1,00,000.00 Dr" / "250.00 Cr" / "" for zero.
inline QString formatBalance(Paise signedBalance) {
    if (signedBalance == 0) return QString();
    return formatRupees(signedBalance < 0 ? -signedBalance : signedBalance) + (signedBalance > 0 ? " Dr" : " Cr");
}

// Parses "1,23,456.78" / "500" / "12.5" into paise using integer maths only (no floating point).
inline bool parseRupees(const QString& text, Paise* out) {
    QString t = text;
    t.remove(',').remove(' ');
    static const QRegularExpression re("^(\\d{1,13})(?:\\.(\\d{1,2}))?$");
    const auto m = re.match(t);
    if (!m.hasMatch()) return false;
    QString frac = m.captured(2);
    while (frac.size() < 2) frac += '0';
    *out = m.captured(1).toLongLong() * 100 + frac.toLongLong();
    return true;
}

} // namespace core
