#include "status.h"
#include <QLabel>
#include <algorithm>
#include <QUrl>

StatusLine::StatusLine(QWidget *parent) : QStatusBar(parent)
{
    setObjectName("status");
    setSizeGripEnabled(false);
    QFont f = font();
    f.setPointSizeF(f.pointSizeF() * 0.9);
    left = new QLabel(this);
    left->setObjectName("statusText");
    left->setFont(f);
    left->setTextFormat(Qt::PlainText);
    // Ignored: a long address must never widen the window; it is shortened to whatever room there is.
    left->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    right = new QLabel(this);
    right->setObjectName("statusInfo");
    right->setFont(f);
    right->setTextFormat(Qt::PlainText);
    addWidget(left, 1);
    addPermanentWidget(right);
}

void StatusLine::setLink(const QUrl &url)
{
    // data: links can be megabytes long; only the start could ever fit.
    link = url.isEmpty() ? QString() : url.toDisplayString().left(2048);
    refresh();
}

void StatusLine::setMessage(const QString &text)
{
    message = text;
    refresh();
}

void StatusLine::setDetails(const QString &text)
{
    if (right->text() != text)
        right->setText(text);
}

QString StatusLine::details() const { return right->text(); }

void StatusLine::resizeEvent(QResizeEvent *e)
{
    QStatusBar::resizeEvent(e);
    refresh();
}

void StatusLine::refresh()
{
    const QString full = text();
    // The middle goes, so both the site and the end of the path stay in view.
    left->setText(left->fontMetrics().elidedText(full, Qt::ElideMiddle, std::max(0, left->width())));
    left->setToolTip(full.size() > 80 ? full : QString());
}
