/**
 * @file TextEdit.cpp
 * @brief Implementation of the standardized custom TextEdit class.
 */

#include <TextEditStyler.hpp>

#include "TextEdit.hpp"

/**
 * @brief Constructs and initializes default text edit behaviors and styling.
 * @param parent Optional parent widget.
 */
TextEdit::TextEdit(QWidget *parent) : QTextEdit(parent) {
    this->setReadOnly(true);
    this->setLineWrapMode(NoWrap);
    this->setAcceptRichText(false);
    this->setUndoRedoEnabled(false);

    TextEditStyler::apply(this);
}
