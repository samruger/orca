#pragma once
#include <QList>
#include <QObject>
#include <QProcess>
#include <QString>
#include <QTimer>

// What orca sends about the page with a question: gathered from the page only when someone asks.
struct PageText {
    QString url;
    QString title;
    QString text;           // the page's visible text
    QString selection;      // what the person selected, if anything
};

// Claude, through the Claude Code command (`claude -p`) the person has signed in to. One `claude` process holds the
// conversation: it starts on the first question, takes each question as a JSON line, and streams the answer back.
// It has no tools, no MCP servers and none of the person's Claude Code settings: it can only read what orca sends.
// After some idle minutes the process stops to free its memory; the next question starts a new one and replays
// the questions and answers so far, so the conversation carries on.
class Assistant : public QObject {
    Q_OBJECT
public:
    struct Turn {
        QString question;
        QString answer;
    };

    explicit Assistant(QObject *parent = nullptr);
    ~Assistant() override;

    // Where `claude` is: the configured path, else PATH, else where installers put it. Empty if it isn't found.
    static QString findClaude(const QString &configured);
    // The text of one question, with the page included when it differs from the one Claude last saw.
    // Long pages are cut at MAX_PAGE characters, and the message says so.
    static QString compose(const QString &question, const PageText &page, bool includePage);
    static QString systemPrompt();
    static const int MAX_PAGE = 200000;

    void setProgram(const QString &path) { program = path; }
    void setModel(const QString &m, const QString &effort) { model = m; this->effort = effort; }
    void setWorkDir(const QString &dir) { workDir = dir; }
    void setIdleLimit(int ms) { idle.setInterval(ms); }

    void ask(const QString &question, const PageText &page);
    void reset();                    // a new conversation: forgets the turns and stops the process
    bool busy() const { return asking; }
    bool running() const { return proc && proc->state() != QProcess::NotRunning; }
    const QList<Turn> &turns() const { return history; }

signals:
    void delta(const QString &text);     // more of the answer
    void finished();                     // the answer is complete
    void failed(const QString &why);     // the answer stopped short, or never started
    void busyChanged(bool busy);

private:
    void start();
    void stop();
    void readOut();
    void line(const QByteArray &json);
    void fail(const QString &why);
    void setBusy(bool on);

    QString program, model = "claude-opus-5-5", effort = "low", workDir;
    QProcess *proc = nullptr;
    QByteArray pending;
    QString errText;
    QList<Turn> history;
    QString pageKey;            // the page Claude has seen in this process: url + a hash of its text
    bool asking = false;
    QTimer idle;
};
