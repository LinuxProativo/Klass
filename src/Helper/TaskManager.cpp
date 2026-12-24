/**
 * @file TaskManager.cpp
 * @brief Handles run command through a terminal and provides bidirectional communication between the helper and GUI.
 */

#include <QSocketNotifier>

#include <HelperProtocol.hpp>
#include <SlackwareUtils.hpp>
#include <TaskManager.hpp>

#include <pty.h>
#include <sys/wait.h>
#include <unistd.h>

/**
 * @brief Constructs a task manager responsible for running commands inside a PTY.
 * @param s Client communication socket.
 * @param parent Parent object.
 */
TaskManager::TaskManager(QLocalSocket *s, QObject *parent) : QObject(parent) {
    socket = s;
}

/**
 * Destructor for TaskManager.
 */
TaskManager::~TaskManager() {
    if (notifier) {
        notifier->setEnabled(false);
        delete notifier;
        notifier = nullptr;
    }
    if (childPid > 0) {
        kill(childPid, SIGTERM);
        int status = 0;
        waitpid(childPid, &status, WNOHANG);
    }
    if (masterFd >= 0) {
        close(masterFd);
        masterFd = -1;
    }
}

/**
 * @brief Starts a command attached to a pseudo-terminal with optional working directory and environment variables.
 * @param cmd Executable name or relative path.
 * @param args Command arguments.
 * @param workingDir Optional working directory applied in the child process before exec.
 * @param envVars Optional KEY=VALUE entries exported in the child process environment.
 */
void TaskManager::startCommand(const QString &cmd, const QStringList &args,
                               const QString &workingDir, const QStringList &envVars) {
    if (childPid > 0)
        return;

    const QByteArray cwdBytes = workingDir.isEmpty() ? QByteArray{} : workingDir.toLocal8Bit();

    QVector<QByteArray> cArgs;
    cArgs.push_back(cmd.toUtf8());
    for (const auto &arg: args)
        cArgs.push_back(arg.toUtf8());

    QVector<QByteArray> cEnv;
    cEnv.reserve(envVars.size());
    for (const auto &env: envVars)
        cEnv.push_back(env.toUtf8());

    childPid = forkpty(&masterFd, nullptr, nullptr, nullptr);

    if (childPid < 0) {
        socket->write(Protocol::ERROR + "Failed to create PTY" + Protocol::SEP);
        childPid = -1;
        emit commandFinished(-1);
        return;
    }

    if (childPid == 0) {
        termios t{};

        if (tcgetattr(STDIN_FILENO, &t) == 0) {
            t.c_lflag &= ~ECHO;
            tcsetattr(STDIN_FILENO, TCSANOW, &t);
        }

        if (!cwdBytes.isEmpty()) {
            if (chdir(cwdBytes.constData()) != 0)
                _exit(EXIT_FAILURE);
        }

        for (auto &kv: cEnv)
            putenv(kv.data());

        QVector<char *> argv;
        argv.reserve(cArgs.size() + 1);
        for (auto &arg: cArgs)
            argv.push_back(arg.data());
        argv.push_back(nullptr);

        execvp(argv[0], argv.data());
        _exit(EXIT_FAILURE);
    }

    notifier = new QSocketNotifier(masterFd, QSocketNotifier::Read, this);

    connect(notifier, &QSocketNotifier::activated, this, [this] {
        char buffer[4096];
        const int bytes = static_cast<int>(read(masterFd, buffer, sizeof(buffer)));

        if (!cancelled && bytes > 0)
            socket->write(Protocol::TASK + QByteArray(buffer, bytes) + Protocol::SEP);

        auto extractExitCode = [](const int status) {
            if (WIFEXITED(status))
                return WEXITSTATUS(status);
            if (WIFSIGNALED(status))
                return 128 + WTERMSIG(status);
            return -1;
        };

        if (bytes == 0 || (bytes < 0 && errno == EIO)) {
            int status = 0;
            waitpid(childPid, &status, 0);
            cancelled = false;

            if (notifier) {
                notifier->setEnabled(false);
                notifier->deleteLater();
                notifier = nullptr;
            }

            close(masterFd);

            masterFd = -1;
            childPid = -1;
            emit commandFinished(extractExitCode(status));
            return;
        }

        int status = 0;

        if (waitpid(childPid, &status, WNOHANG) == childPid) {
            cancelled = false;

            if (notifier) {
                notifier->setEnabled(false);
                notifier->deleteLater();
                notifier = nullptr;
            }

            close(masterFd);

            masterFd = -1;
            childPid = -1;
            emit commandFinished(extractExitCode(status));
        }
    });
}

/**
 * @brief Sends user input to the running process.
 * @param input Input data.
 */
void TaskManager::sendInput(const QByteArray &input) const {
    if (masterFd < 0)
        return;

    QByteArray data = input;

    if (!data.endsWith('\n'))
        data.append('\n');

    write(masterFd, data.constData(), data.size());
}

/**
 * @brief Sends an interrupt signal to the running process.
 */
void TaskManager::cancelCommand() {
    if (childPid > 0) {
        cancelled = true;
        kill(childPid, SIGINT);
    }
}
