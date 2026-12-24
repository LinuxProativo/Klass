/**
 * @file TerminalView.cpp
 * @brief Implementation of TerminalView with ANSI color interpretation, carriage return in-place progress bar handling,
 *        and block cursor rendering.
 */

#include <QPainter>
#include <QScrollBar>
#include <QTextBlock>

#include <TerminalView.hpp>
#include <TextEditStyler.hpp>

namespace {
    constexpr auto DEFAULT_FG = QColor(0xc9, 0xd1, 0xd9);
    constexpr auto DEFAULT_BG = QColor(0x0d, 0x11, 0x17);
}

/**
 * @brief Constructs the terminal view, initializes default format and sets up cursor blink timer.
 * @param parent Parent widget.
 */
TerminalView::TerminalView(QWidget *parent) : QTextEdit(parent) {
    TextEditStyler::apply(this);

    defaultFormat.setForeground(DEFAULT_FG);
    defaultFormat.setBackground(Qt::transparent);
    defaultFormat.setFontWeight(QFont::Normal);
    defaultFormat.setFontUnderline(false);
    currentFormat = defaultFormat;

    blinkTimer = new QTimer(this);
    blinkTimer->setInterval(530);

    connect(blinkTimer, &QTimer::timeout, this, [this] {
        cursorVisible = !cursorVisible;
        viewport()->update();
    });
}

/**
 * @brief Resets text attributes back to terminal default colors.
 */
void TerminalView::resetFormat() {
    currentFormat = defaultFormat;
}

/**
 * @brief Resolves standard ANSI 16-color codes (30-37 normal, 90-97 high-intensity).
 * @param code ANSI color index.
 * @return Resolved QColor adapted to dark terminal background.
 */
QColor TerminalView::standardAnsiColor(const int code) {
    switch (code) {
        case 30: return QColor(0x48, 0x4f, 0x58); // Black (Dark Gray)
        case 31: return QColor(0xff, 0x7b, 0x72); // Red
        case 32: return QColor(0x7e, 0xe7, 0x87); // Green
        case 33: return QColor(0xd2, 0x99, 0x22); // Yellow
        case 34: return QColor(0x58, 0xa6, 0xff); // Blue
        case 35: return QColor(0xbc, 0x8c, 0xff); // Magenta
        case 36: return QColor(0x39, 0xc5, 0xcf); // Cyan
        case 37: return QColor(0xc9, 0xd1, 0xd9); // White
        case 90: return QColor(0x6e, 0x76, 0x81); // Bright Black
        case 91: return QColor(0xff, 0xa1, 0x98); // Bright Red
        case 92: return QColor(0x56, 0xd3, 0x64); // Bright Green
        case 93: return QColor(0xe3, 0xb3, 0x41); // Bright Yellow
        case 94: return QColor(0x79, 0xc0, 0xff); // Bright Blue
        case 95: return QColor(0xd2, 0xa8, 0xff); // Bright Magenta
        case 96: return QColor(0x56, 0xd4, 0xdd); // Bright Cyan
        case 97: return QColor(0xf0, 0xf6, 0xfc); // Bright White
        default: return DEFAULT_FG;
    }
}

/**
 * @brief Parses parameters of an ANSI SGR sequence (e.g. "0", "1;31", "38;2;255;0;0") and updates currentFormat.
 * @param codes List of parsed integer parameter strings.
 */
void TerminalView::applyAnsiCodes(const QStringList &codes) {
    if (codes.isEmpty()) {
        resetFormat();
        return;
    }

    for (int i = 0; i < codes.size(); ++i) {
        bool ok = false;
        const int code = codes.at(i).toInt(&ok);
        if (!ok) continue;

        if (code == 0) {
            resetFormat();
        } else if (code == 1) {
            currentFormat.setFontWeight(QFont::Bold);
        } else if (code == 2 || code == 22) {
            currentFormat.setFontWeight(QFont::Normal);
        } else if (code == 4) {
            currentFormat.setFontUnderline(true);
        } else if (code == 24) {
            currentFormat.setFontUnderline(false);
        } else if (code == 7) {
            const QBrush fg = currentFormat.foreground();
            currentFormat.setForeground(currentFormat.background().isOpaque() ? currentFormat.background() : QBrush(DEFAULT_BG));
            currentFormat.setBackground(fg.color().isValid() ? fg : QBrush(DEFAULT_FG));
        } else if (code == 27) {
            currentFormat.setForeground(DEFAULT_FG);
            currentFormat.setBackground(Qt::transparent);
        } else if ((code >= 30 && code <= 37) || (code >= 90 && code <= 97)) {
            currentFormat.setForeground(standardAnsiColor(code));
        } else if (code == 39) {
            currentFormat.setForeground(DEFAULT_FG);
        } else if ((code >= 40 && code <= 47) || (code >= 100 && code <= 107)) {
            const int fgEquivalent = code >= 100 ? (code - 10) : (code - 10);
            currentFormat.setBackground(standardAnsiColor(fgEquivalent));
        } else if (code == 49) {
            currentFormat.setBackground(Qt::transparent);
        } else if (code == 38 || code == 48) {
            const bool isFg = (code == 38);
            if (i + 1 < codes.size()) {
                const int mode = codes.at(i + 1).toInt();
                if (mode == 5 && i + 2 < codes.size()) { // 256 colors
                    const int colorIdx = codes.at(i + 2).toInt();
                    QColor c;
                    if (colorIdx < 16) {
                        c = standardAnsiColor(colorIdx < 8 ? (30 + colorIdx) : (90 + colorIdx - 8));
                    } else if (colorIdx >= 232) { // Grayscale ramp
                        const int gray = 8 + (colorIdx - 232) * 10;
                        c = QColor(gray, gray, gray);
                    } else { // 6x6x6 color cube
                        const int idx = colorIdx - 16;
                        const int r = (idx / 36) * 51;
                        const int g = ((idx % 36) / 6) * 51;
                        const int b = (idx % 6) * 51;
                        c = QColor(r, g, b);
                    }
                    if (isFg) currentFormat.setForeground(c);
                    else currentFormat.setBackground(c);
                    i += 2;
                } else if (mode == 2 && i + 4 < codes.size()) { // TrueColor RGB
                    const int r = qBound(0, codes.at(i + 2).toInt(), 255);
                    const int g = qBound(0, codes.at(i + 3).toInt(), 255);
                    const int b = qBound(0, codes.at(i + 4).toInt(), 255);
                    const QColor c(r, g, b);
                    if (isFg) currentFormat.setForeground(c);
                    else currentFormat.setBackground(c);
                    i += 4;
                }
            }
        }
    }
}

/**
 * @brief Enables or disables the blinking cursor overlay.
 * @param enabled True to start blinking, false to stop and hide cursor.
 */
void TerminalView::setCursorBlinking(const bool enabled) {
    blinkEnabled = enabled;

    if (enabled) {
        cursorVisible = true;
        blinkTimer->start();
    } else {
        blinkTimer->stop();
        cursorVisible = false;
    }

    viewport()->update();
}

/**
 * @brief Runs action while preserving the current scroll position.
 * @param action The operation to run (e.g. document insertion).
 */
void TerminalView::withPreservedScroll(const std::function<void()> &action) const {
    QScrollBar *vBar = verticalScrollBar();
    const int savedScroll = vBar->value();
    const bool wasAtBottom = savedScroll >= vBar->maximum() - 2;

    action();

    if (wasAtBottom) {
        vBar->setValue(vBar->maximum());
    } else if (vBar->value() != savedScroll) {
        vBar->setValue(savedScroll);
    }
}

/**
 * @brief Inserts raw text chunks into the document, interpreting '\r' as a carriage return to overwrite the current line in-place.
 * @param cursor Active QTextCursor positioned at document end.
 * @param chunk Pure text chunk (free of ANSI escape sequences).
 */
void TerminalView::insertChunkHandlingCR(QTextCursor &cursor, const QString &chunk) {
    if (chunk.isEmpty()) return;

    qsizetype start = 0;
    const qsizetype total = chunk.size();

    while (start < total) {
        const qsizetype crIdx = chunk.indexOf(u'\r', start);

        if (crIdx == -1) {
            // Nenhum '\r' no restante do chunk
            if (atCarriageReturn) {
                // Se o primeiro caractere for '\n', era um '\r\n' cortado entre chunks
                if (chunk.at(start) == u'\n') {
                    cursor.insertText(QStringLiteral("\n"), currentFormat);
                    ++start;
                } else {
                    // Caractere normal: sobrescreve a linha atual (comportamento de terminal com wget/curl)
                    cursor.select(QTextCursor::LineUnderCursor);
                    cursor.removeSelectedText();
                }
                atCarriageReturn = false;
            }

            if (start < total) {
                cursor.insertText(chunk.mid(start), currentFormat);
            }
            break;
        }

        // Texto que antecede o '\r'
        if (crIdx > start) {
            if (atCarriageReturn) {
                if (chunk.at(start) == u'\n') {
                    cursor.insertText(QStringLiteral("\n"), currentFormat);
                    ++start;
                } else {
                    cursor.select(QTextCursor::LineUnderCursor);
                    cursor.removeSelectedText();
                }
                atCarriageReturn = false;
            }

            if (crIdx > start) {
                cursor.insertText(chunk.mid(start, crIdx - start), currentFormat);
            }
        }

        // Agora estamos exatamente no '\r' em crIdx
        if (crIdx + 1 < total && chunk.at(crIdx + 1) == u'\n') {
            // Sequência padrão de nova linha CRLF: avança linha normalmente sem sobrescrever
            cursor.insertText(QStringLiteral("\n"), currentFormat);
            atCarriageReturn = false;
            start = crIdx + 2;
        } else if (crIdx + 1 == total) {
            // '\r' no final exato do chunk: aguarda próximo chunk para decidir se vem '\n' ou texto
            atCarriageReturn = true;
            start = total;
        } else {
            // '\r' seguido imediatamente de texto (barra de progresso tipo wget)
            atCarriageReturn = true;
            start = crIdx + 1;
        }
    }
}

/**
 * @brief Appends text streaming from PTY, interpreting ANSI color escapes and carriage return overwrites.
 * @param text Raw incoming string chunk.
 */
void TerminalView::appendTerminalText(const QString &text) {
    if (text.isEmpty()) return;

    withPreservedScroll([this, &text] {
        QString input = pendingEscape + text;
        pendingEscape.clear();

        QTextCursor cursor(document());
        cursor.movePosition(QTextCursor::End);
        cursor.beginEditBlock();

        qsizetype i = 0;
        const qsizetype len = input.size();

        while (i < len) {
            const qsizetype escIdx = input.indexOf(u"\x1b[", i);
            if (escIdx == -1) {
                if (input.endsWith(u'\x1b')) {
                    pendingEscape = QStringLiteral("\x1b");
                    input.chop(1);
                }
                insertChunkHandlingCR(cursor, input.mid(i));
                break;
            }

            // Insere texto que estava antes da sequência de escape
            if (escIdx > i) {
                insertChunkHandlingCR(cursor, input.mid(i, escIdx - i));
            }

            // Procura o terminador da sequência CSI (letras entre '@' (0x40) e '~' (0x7e))
            qsizetype termIdx = escIdx + 2;
            while (termIdx < len && (input.at(termIdx) < u'@' || input.at(termIdx) > u'~')) {
                ++termIdx;
            }

            if (termIdx >= len) {
                pendingEscape = input.mid(escIdx);
                break;
            }

            const QChar command = input.at(termIdx);
            const QString params = input.mid(escIdx + 2, termIdx - (escIdx + 2));

            if (command == u'm') {
                // SGR (Select Graphic Rendition) - Cores e estilos
                applyAnsiCodes(params.split(u';', Qt::SkipEmptyParts));
            } else if (command == u'K') {
                // Erase in Line (\x1b[K / \x1b[0K): apaga da posição do cursor até o fim da linha
                // Muito usado pelo wget/curl após um '\r' para limpar restos da linha anterior
                cursor.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
                cursor.removeSelectedText();
            }

            i = termIdx + 1;
        }

        cursor.endEditBlock();
    });
}

/**
 * @brief Deletes the last character in the document, preserving the scroll position.
 */
void TerminalView::deleteLastChar() {
    withPreservedScroll([this] {
        QTextCursor cursor(document());
        cursor.movePosition(QTextCursor::End);
        cursor.deletePreviousChar();
    });
}

/**
 * @brief Resets terminal document, pending escape buffer and active formats.
 */
void TerminalView::clearTerminal() {
    pendingEscape.clear();
    atCarriageReturn = false;
    resetFormat();
    clear();
}

/**
 * @brief Paints the widget and overlays a blinking block cursor at the end of the text content.
 * @param event Paint event.
 */
void TerminalView::paintEvent(QPaintEvent *event) {
    QTextEdit::paintEvent(event);

    if (!blinkEnabled || !cursorVisible)
        return;

    QRect r;
    withPreservedScroll([this, &r] {
        QTextCursor tc(document());
        tc.movePosition(QTextCursor::End);
        r = cursorRect(tc);
    });

    const int cursorWidth = fontMetrics().horizontalAdvance(QChar(' '));

    QPainter painter(viewport());
    painter.fillRect(r.x(), r.y(), cursorWidth, r.height(), DEFAULT_FG);
}
