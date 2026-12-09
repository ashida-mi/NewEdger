#include "pixmapdropdown.h"
#include <QHBoxLayout>
#include <QCursor>
#include <QDebug>

PixmapDropdown::PixmapDropdown(QWidget *initiator, QWidget *parent, const QVector<Option> &options)
    : QDialog(parent), options(options), initiator(initiator)
{
    setWindowFlags(Qt::Popup | Qt::FramelessWindowHint | Qt::NoDropShadowWindowHint);
    setAttribute(Qt::WA_TranslucentBackground);
    setFixedSize(initiator->width() + 5, (initiator->height() + 5) * options.size());

    setupUI();
}

void PixmapDropdown::setupUI()
{
    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    for (const auto &option : options) {
        makeOptionWidget(option, layout);
    }

    setLayout(layout);
}

void PixmapDropdown::makeOptionWidget(const Option &option, QVBoxLayout *layout)
{
    QWidget *optionWidget = new QWidget(this);
    QHBoxLayout *optionLayout = new QHBoxLayout(optionWidget);
    optionLayout->setContentsMargins(0, 0, 3, 0);
    optionLayout->setSpacing(0);

    QLabel *imageLabel = new QLabel(this);
    QPixmap pixmap(option.image);
    imageLabel->setPixmap(pixmap.scaled(initiator->width(), initiator->height(), Qt::KeepAspectRatio, Qt::SmoothTransformation));

    optionLayout->addWidget(imageLabel, 0, Qt::AlignCenter);
    optionWidget->setLayout(optionLayout);
    optionWidget->setCursor(Qt::PointingHandCursor);
    optionWidget->setStyleSheet("background: transparent; border: none;");

    // Connect click event
    optionWidget->installEventFilter(this);
    optionWidget->setProperty("optionName", option.name);
    optionWidget->setProperty("optionImage", option.image);

    layout->addWidget(optionWidget);
}

bool PixmapDropdown::eventFilter(QObject *obj, QEvent *event)
{
    if (event->type() == QEvent::MouseButtonPress) {
        QWidget *optionWidget = qobject_cast<QWidget *>(obj);
        if (optionWidget) {
            Option option = {
                optionWidget->property("optionName").toString(),
                optionWidget->property("optionImage").toString()};
            setOption(option);
        }
        return true;
    }
    return QDialog::eventFilter(obj, event);
}

void PixmapDropdown::setOption(const Option &option)
{
    if (initiator) {
        QLabel *initiatorLabel = qobject_cast<QLabel *>(initiator);
        if (initiatorLabel) {
            initiatorLabel->setPixmap(QPixmap(option.image));
            emit optionSelected(option);
        }
    }
    accept();
}
QString PixmapDropdown::getInitiatorName()
{
    return initiator->objectName();
}

void PixmapDropdown::adjustPosition(const QPoint &buttonPos, const QSize &buttonSize, const QWidget *mainWindow)
{
    QRect mainWindowRect = mainWindow->geometry();
    int x = buttonPos.x();
    int y = buttonPos.y() + buttonSize.height();

    if (x + width() > mainWindowRect.right()) {
        x = mainWindowRect.right() - width();
    }

//  if (y + height() > mainWindowRect.bottom()) { 下記に修正
    if (buttonPos.y() > 300 ) {
        y = buttonPos.y() - height();
    }
    // qDebug() << "buttonPos.y:" << buttonPos.y()
    //          << "height:" << height()
    //          << "center:" << (mainWindowRect.bottom() - mainWindowRect.top());
    move(x, y);
}
