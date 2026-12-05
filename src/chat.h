#pragma once
#include <QWidget>
#include <functional>

class Assistant;
class QLabel;
class QPlainTextEdit;
class QPushButton;
class QTextBrowser;
class QTimer;
class QUrl;

// The Claude panel beside the page: the conversation, a box to ask in, and buttons for common asks.
class ChatPanel : public QWidget {
    Q_OBJECT
public:
    ChatPanel(Assistant *assistant, bool privateWindow, QWidget *parent = nullptr);
    // Asks as if typed. The window supplies the page with it.
    void send(const QString &question);
    void focusInput();
    QString transcript() const;          // what the panel shows, as Markdown (for tests)
    QString status() const;

    std::function<void(const QString &question)> onAsk;     // the window gathers the page, then asks
    std::function<void(const QUrl &url)> onLink;

protected:
    bool eventFilter(QObject *o, QEvent *e) override;

private:
    void render();
    void setStatus(const QString &s);

    Assistant *assistant;
    QTextBrowser *log = nullptr;
    QPlainTextEdit *input = nullptr;
    QPushButton *summarize = nullptr, *fresh = nullptr;
    QLabel *statusLabel = nullptr;
    QTimer *repaint = nullptr;
    QString errorNote;
};
