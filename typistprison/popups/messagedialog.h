#pragma once

#include <QDialog>

class HoverButton;
class QHBoxLayout;
class QVBoxLayout;

class MessageDialog : public QDialog {
public:
    static void alert(QWidget *parent, const QString &title, const QString &message);
    static bool confirmDelete(QWidget *parent, const QString &message);
    static QString projectName(QWidget *parent);

protected:
    MessageDialog(QWidget *parent, const QString &title, const QString &message);
    enum class Role { Neutral, Positive, Destructive };
    HoverButton *addAction(const QString &text, Role role, const QString &icon = {});

private:
    QVBoxLayout *content;
    QHBoxLayout *actions;
};
