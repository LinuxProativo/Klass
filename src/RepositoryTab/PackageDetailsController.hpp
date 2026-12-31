/**
 * @file PackageDetailsController.hpp
 * @brief Controller responsible for populating package/SlackBuild Info, Files, and README panels.
 */

#ifndef PACKAGEDETAILSCONTROLLER_HPP
#define PACKAGEDETAILSCONTROLLER_HPP

#include <atomic>
#include <memory>

#include <QComboBox>
#include <QFutureWatcher> //NOLINT
#include <QObject>
#include <QStringListModel>
#include <QTabWidget>

#include <PackageTableModel.hpp>
#include <Packages.hpp>
#include <TextEdit.hpp>

/**
 * @struct ReadmeFetchResult
 * @brief Holds all README files loaded asynchronously for a SlackBuild entry.
 */
struct ReadmeFetchResult {
    quint64 requestId{0};
    QString signature{};
    QList<QPair<QString, QString> > entries{};
    bool hadNetworkError{false};
};

/**
 * @class PackageDetailsController
 * @brief Updates the Info, Files, and README panels owned by RepositoryTab.
 */
class PackageDetailsController final : public QObject {
    Q_OBJECT

public:
    explicit PackageDetailsController(Packages *packagesManager, QTabWidget *detailsTab, TextEdit *infoText,
                                      QStringListModel *fileModel, QComboBox *readmeCombo, TextEdit *readmeText,
                                      QObject *parent = nullptr);

    ~PackageDetailsController() override;

    void showDetails(const PackageRowData &rowData, const QString &fallbackRepoName,
                     const QMap<QString, QString> &mirrorMap, bool isSlackBuild);

    void updateFileList();

    void updateReadme();

private:
    static constexpr int INFO_TAB_INDEX = 0;
    static constexpr int FILES_TAB_INDEX = 1;
    static constexpr int README_TAB_INDEX = 2;

    [[nodiscard]] static QStringList extractReadmeFiles(const QString &filesField);

    [[nodiscard]] static QString buildSlackBuildFolderUrl(QString mirrorUrl, QString location);

    static bool readTextFile(const QString &path, QString &outText);

    void renderBinaryInfo(const PackageRowData &rowData, const QString &repoName,
                          const QMap<QString, QString> &mirrorMap);

    void renderSlackBuildInfo(const PackageRowData &rowData, const QString &repoName,
                              const QMap<QString, QString> &mirrorMap);

    void clearReadmeView();

    void onReadmeLoaded();

    void onReadmeSelectionChanged(int index) const;

    void setupTextFormats(const QStringList &labels);

    void appendField(QTextCursor cursor, const QString &label, const QString &value) const;

    void appendDependencyField(QTextCursor cursor, const QString &label, const QString &value) const;

    Packages *packagesManager{};
    QTabWidget *detailsTab{};
    TextEdit *infoText{};
    QStringListModel *fileModel{};
    QComboBox *readmeCombo{};
    TextEdit *readmeText{};
    QFutureWatcher<ReadmeFetchResult> *readmeWatcher{};

    QString activeFileSignature{}, activeReadmeSignature{}, selectedPkgName{}, selectedPkgVersion{};
    QString selectedSbRepo{}, selectedSbMirrorUrl{}, selectedSbLocation{}, selectedSbFiles{};
    QList<QPair<QString, QString> > currentReadmeEntries{};
    std::shared_ptr<std::atomic<quint64> > latestReadmeReqId{std::make_shared<std::atomic<quint64> >(0)};
    QTextBlockFormat depMidFormat{}, depLastFormat{}, descFormat{}, fieldFormat{};
    QTextCharFormat boldFormat{}, normalFormat{};
    bool selectedPkgInstalled{false}, selectedIsSlackBuild{false};
};

#endif
