#ifndef FAILEDPRISONERDIALOG_H
#define FAILEDPRISONERDIALOG_H

#include <QDialog>
#include <QWidget>
#include "../utils/closebuttonwidget.h"
#include "../utils/hoverbutton.h"

class FailedPrisonerDialog : public QDialog {
    Q_OBJECT

public:
    explicit FailedPrisonerDialog(QWidget *parent, bool exitedFullScreen);

private slots:
    void onAcknowledgeClicked();

private:
    void centerOnScreen();
    
    HoverButton *acknowledgeButton;
};

#endif // FAILEDPRISONERDIALOG_H
