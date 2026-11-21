/**
 * @file About.hpp
 * @brief Header for About viewer dialog.
 */

#ifndef ABOUT_HPP
#define ABOUT_HPP

#include <QFile>
#include <QLabel>
#include <QPushButton>
#include <QTextEdit>
#include <QVBoxLayout>

#include <DefaultPath.hpp>
#include <Dialog.hpp>

/**
 * @class About
 * @brief Displays application information such as version, authorship, and licensing details in a dedicated dialog.
 */
class About : public Dialog {
    Q_OBJECT

public:
    explicit About(QWidget *parent = nullptr);

private:
    QLabel *iconLabel{}, *titleLabel{}, *versionLabel{}, *descLabel{}, *klassLabel{}, *iconsLabel{};
    QVBoxLayout *layout{}, *textLayout{};
};

#endif
