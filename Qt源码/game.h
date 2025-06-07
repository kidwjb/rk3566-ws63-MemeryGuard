#ifndef GAME_H
#define GAME_H

#include <QWidget>
#include <QStackedLayout>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlError>
#include <QDebug>
#include <QLabel>
#include <QSerialPort>

namespace Ui {
class game;
}

class game : public QWidget
{
    Q_OBJECT

public:
    explicit game(QWidget *parent = nullptr,QSerialPort *serialPort = nullptr);
    ~game();

    QWidget *getGameWidget();

    int getQuestionId(int rowCount);

    void showQuestion(int id);

    bool isRepeat(int randomCount);

    int dbRowCount();


signals:
    void sendEmit();
    void sendOver();//游戏结束

private slots:
    void on_button_clicked();

    void on_choiceA_clicked();

    void on_choiceB_clicked();

    void on_choiceC_clicked();

    void gameStart();

    void on_pushButton_clicked();

    void gameOver();

private:
    Ui::game *ui;
    QStackedLayout* gameLayout;
    int questionID[10];
    int answeredID[10];
    int count;
    int rowCount;
    QSerialPort *gameSerial;
};

#endif // GAME_H
