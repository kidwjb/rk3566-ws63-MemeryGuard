#include "game.h"
#include "ui_game.h"
#include <QPushButton>
#include <QButtonGroup>
#include <QRandomGenerator>
#include <QTimer>
#include "widget.h"

game::game(QWidget *parent,QSerialPort *serialPort) :
    QWidget(parent),
    ui(new Ui::game),
    count(0),
    gameSerial(serialPort)
{
    ui->setupUi(this);
    gameLayout = new QStackedLayout(ui->gameBackground);

    QWidget *await = new QWidget(this);

    gameLayout->addWidget(await);
    gameLayout->addWidget(ui->gameBody);
    gameLayout->addWidget(ui->finish);

    ui->choiceA->setStyleSheet("#choiceA {"
                               "    color: black;"
                               "}"
                               "#choiceA:checked {"
                               "    color: #FF5733;"  // 选中时为橙色
                               "}");
    ui->choiceB->setStyleSheet("#choiceB {"
                               "    color: black;"
                               "}"
                               "#choiceB:checked {"
                               "    color: #FF5733;"  // 选中时为橙色
                               "}");
    ui->choiceC->setStyleSheet("#choiceC {"
                               "    color: black;"
                               "}"
                               "#choiceC:checked {"
                               "    color: #FF5733;"  // 选中时为橙色
                               "}");


    rowCount = this->dbRowCount();//获取数据库一共有多少行数据
    QObject::connect(this,&game::sendEmit,this,&game::gameStart);
    QObject::connect(this,&game::sendOver,this,&game::gameOver);
}

game::~game()
{
    delete ui;
}

QWidget *game::getGameWidget()
{
    return ui->background;
}

//开始和结束训练按钮
void game::on_button_clicked()
{
    //训练开始
    if(ui->button->isChecked())
    {
        ui->button->setText("结束训练");
        ui->choiceA->setChecked(false);
        ui->choiceC->setChecked(false);
        ui->choiceB->setChecked(false);
        gameLayout->setCurrentIndex(1);
        emit this->sendEmit();
    }
    //训练结束
    else
    {
        ui->button->setText("开始训练->");
        gameLayout->setCurrentIndex(0);
        count = 0;
    }
}

void game::on_choiceA_clicked()
{
    ui->choiceB->setChecked(false);
    ui->choiceC->setChecked(false);
}

void game::on_choiceB_clicked()
{
    ui->choiceA->setChecked(false);
    ui->choiceC->setChecked(false);
}

void game::on_choiceC_clicked()
{
    ui->choiceB->setChecked(false);
    ui->choiceA->setChecked(false);
}

//游戏主体
//通过随机数生成获取题目ID，然后根据ID显示题目
void game::gameStart()
{
    questionID[count] = game::getQuestionId(rowCount);
    game::showQuestion(questionID[count]);
    count++;
}

int game::getQuestionId(int rowCount)
{
    int randomInt = 0;
    while(1)
    {
        // 生成 1~rowcount 之间的随机整数
        randomInt = QRandomGenerator::global()->bounded(1,rowCount + 1);
        qDebug() << "random num" << randomInt;
        if(isRepeat(randomInt))//题目不能重复
            break;
    }
    return randomInt;
}

void game::showQuestion(int id)
{
    QSqlQuery query;
    QString sqlCount = QString("SELECT * FROM question WHERE id = %1").arg(id);
    if(!query.exec(sqlCount))
    {
        qDebug() << "query fail" << query.lastError();
    }
    if(query.next())
    {
        QString type = query.value("type").toString();
        QString content = query.value("content").toString();
        QString choice_a = query.value("choiceA").toString();
        QString choice_b = query.value("choiceB").toString();
        QString choice_c = query.value("choiceC").toString();
        //QString answer = query.value("answer").toString();
        int grade = query.value("grade").toInt();

        if(type == "single_choice")
        {
            ui->type->setText("选择题");
        }
        else if(type == "true_false")
        {
            ui->type->setText("判断题");
        }

        ui->Question->setText(content);
        ui->choiceA->setText(choice_a);
        ui->choiceB->setText(choice_b);
        ui->choiceC->setText(choice_c);
        if(grade == 1)
        {
            ui->grade->setText("简单");
        }
        else if(grade == 2)
        {
            ui->grade->setText("中等");
        }
        else if(grade == 3)
        {
            ui->grade->setText("困难");
        }
    }
}

bool game::isRepeat(int randomCount)
{
    int i = 0;
    for(i = 0;i < count;i++)
    {
        if(questionID[i] == randomCount)
        {
            return 0;
        }
    }
    return 1;
}

int game::dbRowCount()
{
    int rowCount = 0;
    QSqlQuery query;
    QString sqlCount = QString("SELECT COUNT(*) FROM question");
    if(!query.exec(sqlCount))
    {
        qDebug() << "query fail" << query.lastError();
    }

    if(query.next())
    {
        rowCount = query.value(0).toInt();
        qDebug() << "the query row:" << rowCount << endl;
    }

    return rowCount;
}

void game::on_pushButton_clicked()
{
    QSqlQuery query;
    QString sqlCount = QString("SELECT * FROM question WHERE id = %1").arg(questionID[count - 1]);
    if(!query.exec(sqlCount))
    {
        qDebug() << "query fail" << query.lastError();
    }
    if(query.next())
    {
        QString answer = query.value("answer").toString();
        if(answer == "A")
        {
            if(ui->choiceA->isChecked())
            {
                ui->hint->setText("恭喜您，答对啦!");
                gameSerial->write("right");
                answeredID[count - 1] = 1;
            }
            else
            {
                ui->hint->setText(QString("很遗憾，正确答案是: %1").arg(answer));
                gameSerial->write("false");
                answeredID[count - 1] = 2;
            }
        }
        else if(answer == "B")
        {
            if(ui->choiceB->isChecked())
            {
                ui->hint->setText("恭喜您，答对啦!");
                gameSerial->write("right");
                answeredID[count - 1] = 1;
            }
            else
            {
                ui->hint->setText(QString("很遗憾，正确答案是: %1").arg(answer));
                gameSerial->write("false");
                answeredID[count - 1] = 2;
            }
        }
        else if(answer == "C")
        {
            if(ui->choiceC->isChecked())
            {
                ui->hint->setText("恭喜您，答对啦!");
                gameSerial->write("right");
                answeredID[count - 1] = 1;
            }
            else
            {
                ui->hint->setText(QString("很遗憾，正确答案是: %1").arg(answer));
                gameSerial->write("false");
                answeredID[count - 1] = 2;
            }
        }
        if(count == rowCount)//后续要把rowcount改为10，一次游戏十道题
        {
            ui->choiceA->setChecked(false);
            ui->choiceB->setChecked(false);
            ui->choiceC->setChecked(false);
            ui->hint->setText("");
            emit this->sendOver();
        }
        else
        {
            // 延迟 2 秒后执行某项操作
            QTimer::singleShot(2000, this, [this]() {
                ui->choiceA->setChecked(false);
                ui->choiceB->setChecked(false);
                ui->choiceC->setChecked(false);
                ui->hint->setText("");
                emit this->sendEmit();
            });
        }

    }
}

void game::gameOver()
{
    int correctCount = 0;
    int i = 0;
    for(i = 0;i < count;i++)
    {
        if(answeredID[i] == 1)
        {
            correctCount++;
        }
    }
    ui->accuracy->setText(QString("%1%").arg(correctCount * 10));
    if(correctCount <= 4)
    {
        gameSerial->write("answer1");
    }
    else if(correctCount >= 5 && correctCount <= 8)
    {
        gameSerial->write("answer2");
    }
    else if(correctCount >= 9)
    {
        gameSerial->write("answer3");
    }
    gameLayout->setCurrentIndex(2);
}

