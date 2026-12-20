#ifndef SAVEMESSAGEBOX_H
#define SAVEMESSAGEBOX_H

#include "messagedialog.h"
#include <QWidget>
#include "../utils/closebuttonwidget.h"
#include "../utils/hoverbutton.h"

class SaveMessageBox : public MessageDialog {
    Q_OBJECT // Necessary macro for signals and slots in Qt

public:
    enum ButtonResult {
        Save,
        Discard,
        Cancel
    };

    explicit SaveMessageBox(QWidget *parent = nullptr);
    ButtonResult getResult() const;

private:
    ButtonResult result = Cancel;
};

#endif // SAVEMESSAGEBOX_H