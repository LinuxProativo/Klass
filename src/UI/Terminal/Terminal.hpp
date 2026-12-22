/**
* @file Terminal.hpp
 * @brief Header for terminal emulation.
 */

#ifndef TERMINAL_HPP
#define TERMINAL_HPP

#include <QPushButton>
#include <QVBoxLayout>

#include <Dialog.hpp>
#include <TerminalView.hpp>

/**
 * @class Terminal
 * @brief Provides a lightweight terminal-like widget that displays process output.
 */
class Terminal final : public Dialog {
    Q_OBJECT

public:
    explicit Terminal(QWidget *parent = nullptr);

    ~Terminal() override;

    void writeOutput(const QByteArray &data) const;

    void setFinished(bool v);

    void setFailed(bool v);

    void setOperationRequest(const bool b) { operationRequest = b; }

    [[nodiscard]] bool isFinished() const { return finished; }

    [[nodiscard]] bool isFailed() const { return failed; }

    bool confirmIfNeeded();

signals:
    void inputEntered(const QByteArray &data);

    void cancelOperationRequest();

    void retryRequested();

protected:
    void keyPressEvent(QKeyEvent *event) override;

    void closeEvent(QCloseEvent *event) override;

private:
    void appendText(const QString &text) const { terminalView->appendTerminalText(text); }

    void onRetryClicked();

    void resetTerminal();

    QHBoxLayout *buttonLayout{};
    QPushButton *btnAction{}, *btnRetry{};
    QVBoxLayout *layout{};

    TerminalView *terminalView{};

    QString inputBuffer{};
    bool finished{false}, failed{false}, operationRequest{false};
};

#endif
