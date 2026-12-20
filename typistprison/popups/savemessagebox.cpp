#include "savemessagebox.h"

SaveMessageBox::SaveMessageBox(QWidget *parent)
    : MessageDialog(parent, tr("Unsaved Changes"),
                    tr("The document has been modified. Do you want to save your changes?"))
{
    auto *discard = addAction(tr("Discard "), Role::Destructive, "discard_file");
    auto *save = addAction(tr("Save "), Role::Positive, "save_file");
    save->setDefault(true);
    save->setFocus();
    connect(save, &QPushButton::clicked, this, [this] {
        result = Save;
        accept();
    });
    connect(discard, &QPushButton::clicked, this, [this] {
        result = Discard;
        accept();
    });
}

SaveMessageBox::ButtonResult SaveMessageBox::getResult() const {
    return result;
}
