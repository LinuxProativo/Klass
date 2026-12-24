/**
 * @file Terminal.cpp
 * @brief Provides a lightweight terminal interface for displaying process output and capturing keyboard input.
 */

#include <QMessageBox>

#include <Terminal.hpp>

/**
 * @brief Constructs the terminal widget and initializes UI components.
 * @param parent Parent widget.
 */
Terminal::Terminal(QWidget *parent) : Dialog(parent) {
    this->setAttribute(Qt::WA_DeleteOnClose, false);
    this->setWindowTitle("Generic Terminal");
    this->minimum();

    terminalView = new TerminalView(this);
    terminalView->setReadOnly(true);
    terminalView->setUndoRedoEnabled(false);
    terminalView->setLineWrapMode(QTextEdit::WidgetWidth);

    terminalView->setStyleSheet(R"(
        QTextEdit {
            background-color: #0d1117;
            color: #c9d1d9;
            font-family: monospace;
            border: none;
        }
    )");

    btnRetry = new QPushButton(tr("Retry"), this);
    btnRetry->setVisible(false);
    connect(btnRetry, &QPushButton::clicked, this, &Terminal::onRetryClicked);

    btnAction = new QPushButton(tr("Cancel"), this);
    connect(btnAction, &QPushButton::clicked, this, &Terminal::close);

    buttonLayout = new QHBoxLayout();
    buttonLayout->addStretch();
    buttonLayout->addWidget(btnRetry);
    buttonLayout->addWidget(btnAction);

    layout = new QVBoxLayout(this);
    layout->setSpacing(10);
    layout->addWidget(terminalView);
    layout->addLayout(buttonLayout);
}

/**
 * @brief Destructor resetting terminal stream buffers and cursor state.
 */
Terminal::~Terminal() {
    resetTerminal();
}

/**
 * @brief Writes output received from the backend process and ensures the cursor blink is active while data is flowing.
 * @param data Raw output data.
 */
void Terminal::writeOutput(const QByteArray &data) const {
    appendText(QString::fromUtf8(data));
    terminalView->setCursorBlinking(true);
}

/**
 * @brief Sets terminal state as finished successfully or running.
 * @param v True if process finished successfully.
 */
void Terminal::setFinished(const bool v) {
    finished = v;
    failed = false;
    btnRetry->setVisible(false);
    btnAction->setText(finished ? tr("Done") : tr("Cancel"));
    terminalView->setCursorBlinking(!finished);
}

/**
 * @brief Sets terminal state to error, displaying Retry and Close instead of Done.
 * @param v True if the operation failed.
 */
void Terminal::setFailed(const bool v) {
    failed = v;
    finished = v;
    btnRetry->setVisible(v);
    btnAction->setText(v ? tr("Close") : tr("Cancel"));
    if (v)
        btnRetry->setDefault(true);
    terminalView->setCursorBlinking(!v);
}

/**
 * @brief Clears current terminal view and emits retryRequested() when Retry is clicked.
 */
void Terminal::onRetryClicked() {
    inputBuffer.clear();
    terminalView->clearTerminal();
    terminalView->setCursorBlinking(true);
    finished = false;
    failed = false;
    btnRetry->setVisible(false);
    btnAction->setText(tr("Cancel"));
    emit retryRequested();
}

/**
 * @brief Resets terminal state and clears all content.
 */
void Terminal::resetTerminal() {
    this->setWindowTitle("Generic Terminal");

    inputBuffer.clear();
    terminalView->clearTerminal();
    terminalView->setCursorBlinking(false);
    finished = false;
    failed = false;
    btnRetry->setVisible(false);
    btnAction->setText(tr("Cancel"));
}

/**
 * @brief Requests user confirmation before closing the terminal if a command is still running.
 * @return True if the terminal can be closed; otherwise, false.
 */
bool Terminal::confirmIfNeeded() {
    if (finished)
        return true;

    const auto ret = QMessageBox::question(
        this,
        tr("Cancel running process"),
        tr("A command is still running. Do you really want to cancel it?"),
        QMessageBox::Yes | QMessageBox::No
    );

    if (ret != QMessageBox::Yes)
        return false;

    if (operationRequest)
        emit cancelOperationRequest();
    return true;
}

/**
 * @brief Handles keyboard input and forwards it to backend process.
 * @param event Keyboard event containing user input.
 */
void Terminal::keyPressEvent(QKeyEvent *event) {
    terminalView->setFocus();

    if (event->matches(QKeySequence::Copy)) {
        terminalView->copy();
        return;
    }

    if (finished)
        return;

    QByteArray out;

    switch (event->key()) {
        case Qt::Key_Return:
        case Qt::Key_Enter:
            out = inputBuffer.toUtf8() + "\n";
            appendText("\n");
            inputBuffer.clear();
            emit inputEntered(out);
            return;
        case Qt::Key_Backspace:
            if (!inputBuffer.isEmpty()) {
                inputBuffer.chop(1);
                terminalView->deleteLastChar();
            }
            return;
        default:
            break;
    }

    if (event->modifiers() & (Qt::ControlModifier | Qt::MetaModifier))
        return;

    if (const QString text = event->text(); !text.isEmpty() && text.at(0).isPrint()) {
        inputBuffer += text;
        appendText(text);
    }
}

/**
 * @brief Handles widget close event.
 * @param event Window close event handler.
 */
void Terminal::closeEvent(QCloseEvent *event) {
    if (!confirmIfNeeded()) {
        event->ignore();
        return;
    }

    resetTerminal();
    operationRequest = false;
    Dialog::closeEvent(event);
}
