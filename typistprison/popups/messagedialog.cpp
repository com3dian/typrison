#include "messagedialog.h"
#include "../utils/closebuttonwidget.h"
#include "../utils/hoverbutton.h"
#include <QLabel>
#include <QLineEdit>
#include <QVBoxLayout>

MessageDialog::MessageDialog(QWidget *parent, const QString &title, const QString &message)
    : QDialog(parent, Qt::Dialog | Qt::FramelessWindowHint)
{
    setWindowTitle(title);
    setAccessibleName(title);
    setAccessibleDescription(message);
    setAttribute(Qt::WA_TranslucentBackground);
    setFixedWidth(400);

    auto *panel = new QWidget(this);
    panel->setObjectName("messagePanel");
    panel->setStyleSheet("#messagePanel { background: #1F2020; border: 1px solid #3A3A3A; border-radius: 9px; }");
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->addWidget(panel);

    auto *layout = new QVBoxLayout(panel);
    layout->setContentsMargins(20, 20, 20, 20);
    layout->setSpacing(2);
    auto *close = new CloseButtonWidget(panel);
    connect(close, &CloseButtonWidget::closeButtonClicked, this, &QDialog::reject);
    layout->addWidget(close, 0, Qt::AlignRight);

    content = new QVBoxLayout;
    content->setSpacing(10);
    auto *label = new QLabel(message, panel);
    label->setTextFormat(Qt::PlainText);
    label->setWordWrap(true);
    label->setStyleSheet("color: white; background: transparent; border: none;");
    content->addWidget(label);
    layout->addLayout(content);
    layout->addSpacing(10);

    actions = new QHBoxLayout;
    actions->setSpacing(10);
    actions->addStretch();
    layout->addLayout(actions);
}

HoverButton *MessageDialog::addAction(const QString &text, Role role, const QString &icon)
{
    auto *button = new HoverButton(text, this);
    button->setIcons({}, {});
    if (!icon.isEmpty()) {
        button->setIcons(QIcon(":/icons/" + icon + ".png"), QIcon(":/icons/" + icon + "_hover.png"));
        button->setLayoutDirection(Qt::RightToLeft);
    }
    const QString base = "background: transparent; border: 1px solid #5A5A5A; color: #BDBDBD;"
                         "border-radius: 4px; padding: 4px 8px;";
    QString hover = "border-color: #999999; color: #DEDEDE;";
    if (role == Role::Positive)
        hover = "border-color: #80bd96; color: #84e0a5;";
    else if (role == Role::Destructive)
        hover = "border-color: #BA6757; color: #E0715C;";
    button->setSilentBehavior(base);
    button->setHoverBehavior(base + hover);
    actions->addWidget(button);
    return button;
}

void MessageDialog::alert(QWidget *parent, const QString &title, const QString &message)
{
    MessageDialog dialog(parent, title, message);
    auto *ok = dialog.addAction(tr("OK"), Role::Neutral);
    ok->setDefault(true);
    connect(ok, &QPushButton::clicked, &dialog, &QDialog::accept);
    dialog.exec();
}

bool MessageDialog::confirmDelete(QWidget *parent, const QString &message)
{
    MessageDialog dialog(parent, tr("Confirm Delete"), message);
    auto *cancel = dialog.addAction(tr("Cancel"), Role::Neutral);
    auto *remove = dialog.addAction(tr("Delete"), Role::Destructive, "discard_file");
    remove->setAutoDefault(false);
    cancel->setDefault(true);
    cancel->setFocus();
    connect(cancel, &QPushButton::clicked, &dialog, &QDialog::reject);
    connect(remove, &QPushButton::clicked, &dialog, &QDialog::accept);
    return dialog.exec() == Accepted;
}

QString MessageDialog::projectName(QWidget *parent)
{
    MessageDialog dialog(parent, tr("Create Project"), tr("Enter project folder name:"));
    auto *input = new QLineEdit(&dialog);
    input->setAccessibleName(tr("Project folder name"));
    input->setStyleSheet("background: #2C2C2C; color: white; border: 1px solid #5A5A5A;"
                         "border-radius: 4px; padding: 6px;");
    dialog.content->addWidget(input);
    auto *cancel = dialog.addAction(tr("Cancel"), Role::Neutral);
    auto *create = dialog.addAction(tr("Create"), Role::Positive);
    create->setDefault(true);
    create->setEnabled(false);
    connect(input, &QLineEdit::textChanged, create, [create](const QString &name) {
        create->setEnabled(!name.isEmpty());
    });
    connect(cancel, &QPushButton::clicked, &dialog, &QDialog::reject);
    connect(create, &QPushButton::clicked, &dialog, &QDialog::accept);
    input->setFocus();
    return dialog.exec() == Accepted ? input->text() : QString();
}
