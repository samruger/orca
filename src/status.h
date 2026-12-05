#pragma once
#include <QStatusBar>
#include <QString>

class QLabel;
class QUrl;

// The strip along the bottom of the window. The left side shows the link under the pointer, or else what the page
// is doing (loading, done, failed). The right side shows small facts about the page: blocked requests, zoom,
// running downloads.
class StatusLine : public QStatusBar {
    Q_OBJECT
public:
    explicit StatusLine(QWidget *parent = nullptr);
    void setLink(const QUrl &url);          // an empty URL means the pointer left the link
    void setMessage(const QString &text);
    void setDetails(const QString &text);
    // What the left side says in full, before it is shortened to fit.
    QString text() const { return link.isEmpty() ? message : link; }
    QString details() const;

protected:
    void resizeEvent(QResizeEvent *e) override;

private:
    void refresh();
    QLabel *left = nullptr;
    QLabel *right = nullptr;
    QString link;
    QString message;
};
