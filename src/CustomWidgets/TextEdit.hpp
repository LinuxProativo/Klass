/**
 * @file TextEdit.hpp
 * @brief Header for custom TextEdit widget.
 */

#ifndef TEXTEDIT_HPP
#define TEXTEDIT_HPP

#include <QTextEdit>

/**
 * @class TextEdit
 * @brief Custom QTextEdit wrapper providing standardized configuration and styling.
 */
class TextEdit : public QTextEdit {
    Q_OBJECT

public:
    explicit TextEdit(QWidget *parent = nullptr);
};

#endif
