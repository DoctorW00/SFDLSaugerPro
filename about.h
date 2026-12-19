#ifndef ABOUT_H
#define ABOUT_H

#include <QDialog>
#include <QSoundEffect>
#include <QLabel>
#include <QMovie>

namespace Ui
{
class About;
}

class About : public QDialog
{
    Q_OBJECT

public:
    explicit About(QWidget *parent = nullptr);
    ~About();
    bool _mediaPlayer;

public slots:
    void playMedia();

private slots:
    void on_lautleise_valueChanged(int value);

protected:
    void closeEvent(QCloseEvent *e) override;
    void changeEvent(QEvent *event) override;

private:
    Ui::About *ui;
    QSoundEffect *soundEffect = nullptr;
    QMovie *movie = nullptr;
    QLabel *processLabel = nullptr;
};

#endif

