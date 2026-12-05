#include "chat.h"
#include "assistant.h"
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollBar>
#include <QTextBrowser>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>

ChatPanel::ChatPanel(Assistant *a, bool privateWindow, QWidget *parent) : QWidget(parent), assistant(a)
{
    setObjectName("chat");
    auto *col = new QVBoxLayout(this);
    col->setContentsMargins(8, 6, 8, 8);
    col->setSpacing(6);

    log = new QTextBrowser(this);
    log->setObjectName("chatLog");
    log->setOpenLinks(false);
    connect(log, &QTextBrowser::anchorClicked, this, [this](const QUrl &u) {
        if (onLink)
            onLink(u);
    });
    col->addWidget(log, 1);

    auto *row = new QHBoxLayout();
    summarize = new QPushButton("Summarize page", this);
    fresh = new QPushButton("New chat", this);
    for (auto *b : {summarize, fresh})
        b->setFocusPolicy(Qt::NoFocus);
    connect(summarize, &QPushButton::clicked, this, [this] { send("Summarize this page."); });
    connect(fresh, &QPushButton::clicked, this, [this] {
        assistant->reset();
        errorNote.clear();
        setStatus(QString());
        render();
        focusInput();
    });
    row->addWidget(summarize);
    row->addStretch(1);
    row->addWidget(fresh);
    col->addLayout(row);

    input = new QPlainTextEdit(this);
    input->setObjectName("chatInput");
    input->setPlaceholderText("Ask about this page…  (Enter sends, Shift+Enter for a new line)");
    input->setFixedHeight(input->fontMetrics().lineSpacing() * 3 + 16);
    input->installEventFilter(this);
    col->addWidget(input);

    statusLabel = new QLabel(this);
    statusLabel->setObjectName("statusInfo");
    statusLabel->setWordWrap(true);
    statusLabel->hide();
    col->addWidget(statusLabel);

    // Re-laying out the whole conversation for every few words is slow on two small cores: at most ten a second.
    repaint = new QTimer(this);
    repaint->setSingleShot(true);
    repaint->setInterval(100);
    connect(repaint, &QTimer::timeout, this, &ChatPanel::render);

    connect(assistant, &Assistant::delta, this, [this] {
        if (!repaint->isActive())
            repaint->start();
    });
    connect(assistant, &Assistant::finished, this, [this] {
        setStatus(QString());
        render();
    });
    connect(assistant, &Assistant::failed, this, [this](const QString &why) {
        errorNote = why;
        setStatus(QString());
        render();
    });
    connect(assistant, &Assistant::busyChanged, this, [this](bool busy) {
        summarize->setEnabled(!busy);
        if (busy)
            setStatus("Claude is thinking…");
    });

    if (privateWindow) {
        // A private window keeps nothing and sends nothing.
        input->setEnabled(false);
        summarize->setEnabled(false);
        fresh->setEnabled(false);
        input->setPlaceholderText("Claude isn't available in private windows.");
    }
    render();
}

void ChatPanel::send(const QString &question)
{
    if (question.trimmed().isEmpty() || assistant->busy() || !input->isEnabled())
        return;
    errorNote.clear();
    setStatus("Reading the page…");
    if (onAsk)
        onAsk(question.trimmed());
    render();
}

void ChatPanel::focusInput() { input->setFocus(); }

QString ChatPanel::transcript() const
{
    QString md;
    for (const auto &t : assistant->turns()) {
        QString q = t.question;
        // The question as a quote block, so it reads apart from the answer.
        md += "> " + q.replace("\n", "\n> ") + "\n\n";
        md += (t.answer.isEmpty() ? QString("…") : t.answer) + "\n\n---\n\n";
    }
    if (!errorNote.isEmpty())
        md += "*" + errorNote.toHtmlEscaped() + "*\n";
    if (md.isEmpty())
        md = "Ask Claude about the page you're on, or anything else. It reads the page only when you ask.\n";
    return md;
}

QString ChatPanel::status() const { return statusLabel->isVisible() ? statusLabel->text() : QString(); }

void ChatPanel::render()
{
    QScrollBar *bar = log->verticalScrollBar();
    const bool atEnd = bar->value() >= bar->maximum() - 4;
    const int was = bar->value();
    log->setMarkdown(transcript());
    bar->setValue(atEnd ? bar->maximum() : was);
}

void ChatPanel::setStatus(const QString &s)
{
    statusLabel->setText(s);
    statusLabel->setVisible(!s.isEmpty());
}

bool ChatPanel::eventFilter(QObject *o, QEvent *e)
{
    if (o == input && e->type() == QEvent::KeyPress) {
        auto *k = static_cast<QKeyEvent *>(e);
        if ((k->key() == Qt::Key_Return || k->key() == Qt::Key_Enter) && !(k->modifiers() & Qt::ShiftModifier)) {
            const QString q = input->toPlainText();
            if (!q.trimmed().isEmpty() && !assistant->busy()) {
                input->clear();
                send(q);
            }
            return true;
        }
    }
    return QWidget::eventFilter(o, e);
}
