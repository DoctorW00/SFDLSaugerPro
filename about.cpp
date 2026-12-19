#include "about.h"
#include "ui_about.h"
#include <QUrl>

About::About(QWidget *parent) : QDialog(parent), ui(new Ui::About)
{
    ui->setupUi(this);

    soundEffect = new QSoundEffect(this);
    soundEffect->setSource(QUrl("qrc:/snd/koala.wav"));
    soundEffect->setLoopCount(QSoundEffect::Infinite);
    soundEffect->setVolume(ui->lautleise->value() / 100.0f);

    movie = new QMovie(":/gfx/koala.gif", QByteArray(), this);

    processLabel = new QLabel(this);
    processLabel->setMovie(movie);
    processLabel->setFixedHeight(144);
    ui->gridLayout->addWidget(processLabel);

    ui->label_credits->setTextFormat(Qt::RichText);
    ui->label_credits->setTextInteractionFlags(Qt::TextBrowserInteraction);
    ui->label_credits->setOpenExternalLinks(true);

    ui->label_3->setMinimumSize(0, 0);
    ui->label_3->setMaximumSize(QWIDGETSIZE_MAX, QWIDGETSIZE_MAX);
    ui->label_3->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Minimum);
    ui->label_3->setWordWrap(true);
    ui->label_3->setText(tr("Version ") + "<b>" + QString(APP_VERSION) + "</b>");
    ui->label_3->updateGeometry();
    ui->label_3->setTextFormat(Qt::RichText);
    ui->label_3->setTextInteractionFlags(Qt::TextBrowserInteraction);
    ui->label_3->setOpenExternalLinks(true);

    ui->label_4->setTextFormat(Qt::RichText);
    ui->label_4->setTextInteractionFlags(Qt::TextBrowserInteraction);
    ui->label_4->setOpenExternalLinks(true);

    _mediaPlayer = false;
}

void About::playMedia()
{
    soundEffect->setVolume(ui->lautleise->value() / 100.0f);
    soundEffect->play();
    movie->start();
    _mediaPlayer = true;
}

About::~About()
{
    _mediaPlayer = false;
    delete ui;
}

void About::closeEvent(QCloseEvent *e)
{
    Q_UNUSED(e);
    soundEffect->stop();
    movie->stop();
    _mediaPlayer = false;
}

void About::on_lautleise_valueChanged(int value)
{
    soundEffect->setVolume(value / 100.0f);
}

void About::changeEvent(QEvent *event)
{
    if(event->type() == QEvent::LanguageChange)
    {
        ui->retranslateUi(this);
    }
    QWidget::changeEvent(event);
}
