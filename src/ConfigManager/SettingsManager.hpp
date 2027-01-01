/**
 * @file SettingsManager.hpp
 * @brief Header for config using QSettings.
 */

#ifndef SETTINGSMANAGER_HPP
#define SETTINGSMANAGER_HPP

#include <QApplication>
#include <QPointer>
#include <QScreen>
#include <QSettings>
#include <QWidget>

/**
 * @class SettingsManager
 * @brief Manages the saving and loading of user preferences and window state using QSettings.
 */
class SettingsManager : public QSettings {
    Q_OBJECT

public:
    explicit SettingsManager(QWidget *window = nullptr);

    static QSize defSize() { return {960, 540}; }

    void windowMaximize(bool b);

    [[nodiscard]] bool windowMaximize() const;

    void windowGeometry(QRect rec);

    [[nodiscard]] QRect windowGeometry() const;

    void autostart(bool b);

    [[nodiscard]] bool autostart() const;

    void startMaximized(bool b);

    [[nodiscard]] bool startMaximized() const;

    void startMinimized(bool b);

    [[nodiscard]] bool startMinimized() const;

    void confirmSelectAllUpdates(bool b);

    [[nodiscard]] bool confirmSelectAllUpdates() const;

    void officialUpdatesOnly(bool b);

    [[nodiscard]] bool officialUpdatesOnly() const;

    void attachPatches(bool b);

    [[nodiscard]] bool attachPatches() const;

    void attachTesting(bool b);

    [[nodiscard]] bool attachTesting() const;

    void checkOnlyOfficialUpdates(bool b);

    [[nodiscard]] bool checkOnlyOfficialUpdates() const;

    void backupOriginalOnOverwrite(bool b);

    [[nodiscard]] bool backupOriginalOnOverwrite() const;

    void pendingDatabaseUpdate(bool b);

    [[nodiscard]] bool pendingDatabaseUpdate() const;

    void includeSlackBuildsInAll(bool b);

    [[nodiscard]] bool includeSlackBuildsInAll() const;

private:
    [[nodiscard]] QPoint center() const { return win ? rect.center() - win->frameGeometry().center() : rect.center(); }

    QPointer<QWidget> win{};
    QRect rect{};
};

#endif
