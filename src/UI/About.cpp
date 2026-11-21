/**
 * @file About.cpp
 * @brief Implementation of the About dialog window that displays application details and version info.
 */

#include <About.hpp>
#include <SlackwareDefines.hpp>
#include <Version.hpp>

/**
 * @brief Constructs an About dialog window with a specified parent widget.
 * @param parent Pointer to the parent widget of this dialog.
 */
About::About(QWidget *parent) : Dialog(parent, Qt::WindowModal) {
    this->setWindowTitle(tr("About"));
    this->setMinimumWidth(500);
    this->fixed();

    QFont titleFont = this->font();
    titleFont.setBold(true);
    titleFont.setPointSize(titleFont.pointSize() + 10);

    const QIcon icon(DefaultPath::defaultPath("klass.svg"));
    iconLabel = new QLabel(this);
    iconLabel->setPixmap(icon.pixmap(QSize(128, 128)));
    iconLabel->setAlignment(Qt::AlignCenter);

    titleLabel = new QLabel(tr("Klass Package Manager"), this);
    titleLabel->setAlignment(Qt::AlignCenter);
    titleLabel->setFont(titleFont);

    titleFont.setPointSize(titleFont.pointSize() - 8);
    versionLabel = new QLabel(VERSION, this);
    versionLabel->setAlignment(Qt::AlignCenter);
    versionLabel->setFont(titleFont);

    descLabel = new QLabel(this);
    descLabel->setWordWrap(true);
    descLabel->setAlignment(Qt::AlignCenter);
    descLabel->setText(
        tr("Klass is a Qt-based graphical interface for Slackware package management, "
            "intuitively organized by categories. Acting as a frontend for pkgbuild, "
            "the tool aims to simplify system maintenance and mitigate instability issues."));

    titleFont.setPointSize(titleFont.pointSize() - 2);
    klassLabel = new QLabel("\n" + tr("Klass Licence") + QStringLiteral(": GNU General Public Licence Version 3"));
    iconsLabel = new QLabel(tr("Material Icons By Google Licence") + QStringLiteral(": Apache License Version 2.0"));
    klassLabel->setAlignment(Qt::AlignCenter);
    iconsLabel->setAlignment(Qt::AlignCenter);
    klassLabel->setFont(titleFont);
    iconsLabel->setFont(titleFont);

    textLayout = new QVBoxLayout();
    textLayout->setSpacing(0);
    textLayout->setContentsMargins(10, 5, 10, 10);
    textLayout->addWidget(descLabel);
    textLayout->addWidget(klassLabel);
    textLayout->addWidget(iconsLabel);

    layout = new QVBoxLayout(this);
    layout->setSpacing(0);
    layout->addWidget(iconLabel);
    layout->addWidget(titleLabel);
    layout->addWidget(versionLabel);
    layout->addLayout(textLayout);
}
