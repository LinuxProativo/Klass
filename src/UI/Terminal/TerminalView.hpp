/**
 * @file TerminalView.hpp
 * @brief Header for TerminalView with ANSI SGR color escape codes and carriage return progress handling.
 */

#ifndef TERMINALVIEW_HPP
#define TERMINALVIEW_HPP

#include <functional>

#include <QColor>
#include <QPaintEvent>
#include <QTextCharFormat>
#include <QTextEdit>
#include <QTimer>

/**
 * @class TerminalView
 * @brief A QTextEdit subclass that interprets ANSI SGR colors, handles carriage return in-place overwrites
 *        for CLI progress bars (like wget/curl), and overlays a blinking block cursor.
 */
class TerminalView final : public QTextEdit {
    Q_OBJECT

public:
    explicit TerminalView(QWidget *parent = nullptr);

    void setCursorBlinking(bool enabled);

    void appendTerminalText(const QString &text);

    void deleteLastChar() const;

    void clearTerminal();

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    void withPreservedScroll(const std::function<void()> &action) const;

    void resetFormat();

    void applyAnsiCodes(const QStringList &codes);

    void insertChunkHandlingCR(QTextCursor &cursor, const QString &chunk);

    static QColor standardAnsiColor(int code);

    QTimer *blinkTimer{};
    QTextCharFormat defaultFormat{};
    QTextCharFormat currentFormat{};
    QString pendingEscape{};
    bool cursorVisible{false}, blinkEnabled{false};
    bool atCarriageReturn{false};
};

#endif
