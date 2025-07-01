#include "widget.h"
#include "ui_widget.h"
#include <QMessageBox>
#include <QDebug>
#include <QTimer>
#include <QDateTime>
#include <QFile>
#include <QPropertyAnimation>
#include <QKeyEvent>
#include <QVBoxLayout>
#include <QRadioButton>
#include "marqueewidget.h"
#include <QThread>
#include "game.h"

game *gameUI = nullptr;

Widget::Widget(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::Widget)
{
    ui->setupUi(this);

    process = new QProcess(this);
    serialPort = new QSerialPort(this);
    serialPort->setPortName("ttyS3");
    serialPort->setBaudRate(115200);
    serialPort->setStopBits(QSerialPort::StopBits::OneStop);
    serialPort->setDataBits(QSerialPort::DataBits::Data8);
    serialPort->setParity(QSerialPort::NoParity);
    serialPort->setFlowControl(QSerialPort::NoFlowControl);
    //打开串口
    if(!serialPort->open(QIODevice::ReadWrite))
    {
        QMessageBox::about(this,"错误","串口打开失败");
        return;
    }
    //每当串口收到新数据时，就自动执行 readData() 函数来处理这些数据
    connect(serialPort,SIGNAL(readyRead()),this,SLOT(readData()));

    gpio = new Gpio();
    // 连接定时器超时信号到检测函数
    connect(keyTimer, &QTimer::timeout, this, &Widget::checkKeys);
    // 每隔 100ms 检测一次按键
    keyTimer->start(200);

    // 消抖定时器：单次触发，延迟 10ms
    debounceTimer->setSingleShot(true);
    connect(debounceTimer, &QTimer::timeout, this, &Widget::debounceCheck);

    // 初始化自定义时间为当前系统时间
    m_customTime = QDateTime::currentDateTime();
    timer = new QTimer(this);
    connect(timer, &QTimer::timeout, this, &Widget::updateTimeDisplay);
    timer->start(1000); // 每秒触发一次

    //初始化备忘录定时器
    reminderTimer = new QTimer(this);
    connect(reminderTimer, &QTimer::timeout, this, &Widget::checkReminders);
    reminderTimer->start(60 * 1000);  // 60秒间隔

    QFile file(":/ui.qss");//换为自己的路径
    //判断文件是否存在
    if(file.exists())
    {
        //以只读方式打开
        file.open(QFile::ReadOnly);
        //以字符串方式保存读出的结果
        QString styleSheet = QLatin1String(file.readAll());
        //设置全局样式
        qApp->setStyleSheet(styleSheet);
        //关闭文件
        file.close();
    }

    //根据数据库类型来连接数据
    db = QSqlDatabase::addDatabase("QSQLITE");
    db.setDatabaseName("./database/memoryGame.db");

    //打开数据库
    if(!db.open())
    {
        qDebug() << "open error" << db.lastError();
        return;
    }

    MarqueeWidget *marquee = new MarqueeWidget(ui->frame_12); // 将 frame 作为父控件
    marquee->setGeometry(ui->frame_12->rect()); // 设置为 frame 的大小
    marquee->setTexts({
        "出门记得带上工牌，带上手机！",
        "每天都要多喝水，保持健康噢！",
        "晨光已爬上窗台，像您年轻时的笑颜",
        "每次做完菜要记得关火噢"
    });
    ui->frame->setGraphicsEffect(shadowBackSet());
    ui->frame_10->setGraphicsEffect(shadowBackSet());
    ui->enviroment->setGraphicsEffect(shadowBackSet());
    ui->frame_2->setGraphicsEffect(shadowBackSet());
    ui->game->setGraphicsEffect(shadowBackSet());
    ui->RFID->setGraphicsEffect(shadowBackSet());


    m_stackedLayout = new QStackedLayout(this);
    m_stackedLayout->addWidget(ui->widget_3);
    gameUI = new game(this,serialPort,this);
    m_stackedLayout->addWidget(gameUI->getGameWidget());
    gameUI->dateInit(&m_customTime);

    Widget::getTodoList();
    Widget::checkReminders();

}

Widget::~Widget()
{
    delete ui;
    delete serialPort;
    delete timer;
    delete keyTimer;
    delete debounceTimer;
    delete gpio;
    delete foucs;
    delete m_stackedLayout;
    delete gameUI;
}

void Widget::readData()
{
    QByteArray arr = serialPort->readAll();
    // 检查数据是否为空
    if (arr.isEmpty()) {
        return;
    }

   // 确保至少有一个字节（防止越界访问）
    if (arr.size() < 1) {
        return;
    }
    // 获取首字节作为标识符
    char header = arr[0];
    // 提取后续数据（从索引1开始）
    QByteArray data = arr.mid(1);
    //qDebug() << data << endl;

    if(header == 'A')//温度
    {
        ui->label_4->setText(QString::fromUtf8(data)); // 转换为QString
    }
    else if(header == 'G')//湿度
    {
        ui->label_14->setText(QString::fromUtf8(data));
    }
    else if(header == 'B')//天气
    {
        QString weather = QString::fromUtf8(data);
        ui->label_3->setText(weather);
        if (weather == "晴")
        {
            ui->tianqi_icon->setStyleSheet(
                        "border-image: url(:/icons/sun.png);");
        }
        else if (weather == "小雨" || weather == "中雨" || weather == "大雨")
        {
            ui->tianqi_icon->setStyleSheet(
                        "border-image: url(:/icons/rain.png);");
        }
        else if (weather == "阴")
        {
            ui->tianqi_icon->setStyleSheet(
                        "border-image: url(:/icons/overcast.png);");
        }
        else if (weather == "多云")
        {
            ui->tianqi_icon->setStyleSheet(
                        "border-image: url(:/icons/tianqi.png);");
        }
    }
    else if(header == 'C')//时间
    {
        QString strTime = QString::fromUtf8(data);
        QDateTime customTime = QDateTime::fromString(strTime, "yyyy-MM-dd HH:mm:ss");
        if (customTime.isValid()) {
            //  更新自定义时间
            m_customTime = customTime;
            gameUI->dateInit(&m_customTime);
            //  立即更新 UI
            ui->label_5->setText(m_customTime.toString("yyyy-MM-dd HH:mm:ss"));
        } else {
            qDebug() << "解析失败，请检查格式是否正确";
        }
    }
    else if(header == 'D')//雷达
    {
        quint8 value = static_cast<quint8>(data.at(1));
        ui->label_19->setText(QString::number(value));
        value = static_cast<quint8>(data.at(4));
        ui->label_20->setText(QString::number(value));
        value = static_cast<quint8>(data.at(2));
        ui->label_32->setText(QString::number(value));
    }
    else if(header == 'E')//烟雾
    {
        ui->label_23->setText(QString::fromUtf8(data)); // 转换为QString
    }
    else if(header == 'F')//RFID
    {
        quint8 value = static_cast<quint8>(data.at(0));//获取得到的是哪个标签
        if(value == 0x01)
        {
            ui->IDCard_Text->setText("已携带");
            carried[0] = 1;
        }
        else if (value == 0x02)
        {
            ui->Bottle_Text->setText("已携带");
            carried[1] = 1;
        }
        else if (value == 0x03)
        {
            ui->Pocket_Text->setText("已携带");
            carried[2] = 1;
        }
        else if(value == 0xBB)
        {
            // 使用lambda捕获this和carried数组（需确保生命周期）
            auto sendUncarried = [this]() {
                if (this->carried[0] == 0) {
                    ui->IDCard_Text->setText("未携带");
                    serialPort->write("uncarried1");
                }
                QTimer::singleShot(1500, [this]() {
                    if (this->carried[1] == 0) {
                        ui->Bottle_Text->setText("未携带");
                        serialPort->write("uncarried2");
                    }
                    QTimer::singleShot(1500, [this]() {
                        if (this->carried[2] == 0) {
                            ui->Pocket_Text->setText("未携带");
                            serialPort->write("uncarried3");
                        }
                    });
                });
            };

            sendUncarried(); // 启动链式调用
        }
    }
    else if(header == 'Z')//界面切换
    {
        if(data == "home")
        {
            m_stackedLayout->setCurrentIndex(0);
        }
        else if(data == "train")
        {
            m_stackedLayout->setCurrentIndex(1);
        }
        else if(data == "start" || data == "end")
        {
            gameUI->buttonClick();
        }
        else if(data == "vedio")
        {
            ui->pushButton->animateClick();
        }
        else if(data == "senceStart" || data == "senceEnd")
        {
            gameUI->SenceCliked();
        }
        else if(data == "daily")
        {
            gameUI->dailyClick();
        }
        else if(data == "meat")
        {
            gameUI->meatClick();
        }
        else if(data == "fruilt")
        {
            gameUI->fruiltClick();
        }
        else if(data == "pack")
        {
            gameUI->packClick();
        }
        else if(data == "exit")
        {
            gameUI->exitButtonClick();
        }

    }
    else
    {
        serialBuffer.append(arr); // 将数据追加到共享缓冲区
        emit newDataAvailable();   // 发出数据更新信号
    }
}

// 槽函数,更新时间
void Widget::updateTimeDisplay()
{
    // 每秒更新一次自定义时间
        m_customTime = m_customTime.addSecs(1);

        // 显示在 label 上
        ui->label_5->setText(m_customTime.toString("yyyy-MM-dd HH:mm:ss"));
}

//检查数据库是否有到时的项
void Widget::checkReminders()
{
    QSqlQuery query;
    QString sqlSelect = QString("SELECT * FROM Reminder "
                                "WHERE trigerTime <= datetime('now', 'localtime')"
                                "  AND isCompleted = 0"
                                "  AND (repeat IS NULL OR repeat != 'completed');");
    if(!query.exec(sqlSelect))
    {
        qDebug() << "checkReminders" << query.lastError();
    }
    else
    {
        int i = 0;
        int count = 0;
        QList<QLabel *> urgency = {
            ui->urgency1,ui->urgency2,ui->urgency3,
            ui->urgency4,ui->urgency5,ui->urgency6
        };
        while(query.next())
        {
            for(i = 0;i < 6;i++)
            {
                if(todoListId[i] == query.value("id").toInt())
                    break;
            }
            urgency[i]->setText("已到时");
            count++;
        }
        if(count > 0)
        {
            QString message = QString("todo%1").arg(count);
            QByteArray data = message.toUtf8();
            serialPort->write(data);
        }
    }
}

//视频播放器
void Widget::on_pushButton_clicked()
{

    QString fileName = "Test.mp4";
        if (fileName.isEmpty()) return;

        // 构造命令参数
        QStringList args;
        args << fileName;  // 只需传入文件名，gst-play-1.0 会自动播放

        // 启动 gst-play-1.0 进程
        process->start("gst-play-1.0", args);

        if (!process->waitForStarted()) {
            QMessageBox::critical(this, "错误", "无法启动 gst-play-1.0 播放器");
        }

}

//阴影设置
QGraphicsDropShadowEffect *Widget::shadowBackSet()
{
    //设置阴影特效
    //创建特效对象
    QGraphicsDropShadowEffect *shadow_effect = new QGraphicsDropShadowEffect(this);
    //设置偏移量，x轴，y轴
    shadow_effect->setOffset(2, 2);
    //设置阴影颜色和透明度
    shadow_effect->setColor(QColor(125, 125, 125, 200));
    //设置阴影外射的尺寸
    shadow_effect->setBlurRadius(10);

    return shadow_effect;
}


void Widget::mousePressEvent(QMouseEvent *event)
{
    m_startPosX = event->x();
    QWidget::mousePressEvent(event);
}

void Widget::mouseMoveEvent(QMouseEvent *event)
{
    // 鼠标移动事件
       m_curPosX = event->x();
       int delta = m_curPosX - m_startPosX; // 计算位移差
       if (delta > 30)
       {
           // 向右翻页操作
           int currentIndex = m_stackedLayout->currentIndex();
           if (currentIndex > 0) {
               QWidget *currentWidget = m_stackedLayout->currentWidget();
               QWidget *prevWidget = m_stackedLayout->widget(currentIndex - 1);
               QPropertyAnimation *animation = new QPropertyAnimation(currentWidget, "pos");
               animation->setDuration(500);
               animation->setStartValue(QPoint(0, 0));
               animation->setEndValue(QPoint(width(), 0));
               animation->start(QAbstractAnimation::DeleteWhenStopped);
               m_stackedLayout->setCurrentWidget(prevWidget);
               prevWidget->setGeometry(-width(), 0, width(), height());
               QPropertyAnimation *animation2 = new QPropertyAnimation(prevWidget, "pos");
               animation2->setDuration(500);
               animation2->setStartValue(QPoint(-width(), 0));
               animation2->setEndValue(QPoint(0, 0));
               animation2->start(QAbstractAnimation::DeleteWhenStopped);
           }
       }
       else if (delta < -30)
       {
           // 向左翻页操作
           int currentIndex = m_stackedLayout->currentIndex();
           if (currentIndex < m_stackedLayout->count() - 1) {
               QWidget *currentWidget = m_stackedLayout->currentWidget();
               QWidget *nextWidget = m_stackedLayout->widget(currentIndex + 1);
               QPropertyAnimation *animation = new QPropertyAnimation(currentWidget, "pos");
               animation->setDuration(500);
               animation->setStartValue(QPoint(0, 0));
               animation->setEndValue(QPoint(-width(), 0));
               animation->start(QAbstractAnimation::DeleteWhenStopped);
               m_stackedLayout->setCurrentWidget(nextWidget);
               nextWidget->setGeometry(width(), 0, width(), height());
               QPropertyAnimation *animation2 = new QPropertyAnimation(nextWidget, "pos");
               animation2->setDuration(500);
               animation2->setStartValue(QPoint(width(), 0));
               animation2->setEndValue(QPoint(0, 0));
               animation2->start(QAbstractAnimation::DeleteWhenStopped);
           }
       }
       // 保存当前位置
       m_startPosX = m_curPosX;

       QWidget::mouseMoveEvent(event);
}

void Widget::mouseReleaseEvent(QMouseEvent *event)
{
    // 鼠标释放事件
        m_startPosX = 0;
        m_curPosX = 0;
        QWidget::mouseReleaseEvent(event);
}

void Widget::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Down) {
            focusNextPrevChild(true); // 自动切换到下一个控件
        }
    else if (event->key() == Qt::Key_Up) {
            focusNextPrevChild(false); // 自动切换到上一个控件
        }
    else if(event->key() == Qt::Key_Enter || event->key() == Qt::Key_Return)
    {
        qDebug() << "key enter" << endl;
        this->foucs = QApplication::focusWidget();
        if(this->foucs)
        {
            qDebug() << this->foucs->objectName() << endl;
            if (QPushButton *button = qobject_cast<QPushButton*>(this->foucs))
            {
                button->animateClick(); // 视觉反馈 + 触发 click()
            }
            else if(QCheckBox *checkbox = qobject_cast<QCheckBox*>(this->foucs))
            {
                checkbox->animateClick();
            }
            else if(QRadioButton *checkbox = qobject_cast<QRadioButton*>(this->foucs))
            {
                checkbox->animateClick();
            }
        }
    }
    else {
            QWidget::keyPressEvent(event); // 其他按键交给基类处理
    }
}

//获取未完成的项
void Widget::getTodoList()
{
    QSqlQuery query;
    QString sqlGet = QString("SELECT * FROM Reminder WHERE isCompleted = 0;");
    QList<QCheckBox *> reminders = {
      ui->reminder1,ui->reminder2,ui->reminder3,
      ui->reminder4,ui->reminder5,ui->reminder6
    };
    int i = 0;

    if(!query.exec(sqlGet))
    {
        qDebug() << "get todoList error" << db.lastError();
    }
    else
    {
        while(query.next())//转到下一条
        {
            QString content = query.value("content").toString();
            int id = query.value("id").toInt();
            reminders[i]->setText(content);
            todoListId[i] = id;
            i++;
        }
    }
}

//切换到游戏界面
void Widget::on_pushButton_2_clicked()
{
    m_stackedLayout->setCurrentIndex(1);
}


void Widget::on_reminder1_clicked()
{
    if(ui->reminder1->text() != NULL)
    {
        QSqlQuery query;
        if(ui->reminder1->isChecked())
        {
            QString sqlUpdate = QString("update Reminder set isCompleted = 1 where id = %1").arg(todoListId[0]);
            if(!query.exec(sqlUpdate))
            {
                qDebug() << "update todoList error" << db.lastError();
            }
            if(ui->urgency1->text() != NULL)
            {
                ui->urgency1->setText("");
            }
        }
        else
        {
            QString sqlUpdate = QString("update Reminder set isCompleted = 0 where id = %1").arg(todoListId[0]);
            if(!query.exec(sqlUpdate))
            {
                qDebug() << "update todoList error" << db.lastError();
            }
        }
    }
}

void Widget::on_reminder2_clicked()
{
    if(ui->reminder2->text() != NULL)
    {
        QSqlQuery query;
        if(ui->reminder2->isChecked())
        {
            QString sqlUpdate = QString("update Reminder set isCompleted = 1 where id = %1").arg(todoListId[1]);
            if(!query.exec(sqlUpdate))
            {
                qDebug() << "update todoList error" << db.lastError();
            }
            if(ui->urgency2->text() != NULL)
            {
                ui->urgency2->setText("");
            }
        }
        else
        {
            QString sqlUpdate = QString("update Reminder set isCompleted = 0 where id = %1").arg(todoListId[1]);
            if(!query.exec(sqlUpdate))
            {
                qDebug() << "update todoList error" << db.lastError();
            }
        }
    }
}

void Widget::on_reminder3_clicked()
{
    if(ui->reminder3->text() != NULL)
    {
        QSqlQuery query;
        if(ui->reminder3->isChecked())
        {
            QString sqlUpdate = QString("update Reminder set isCompleted = 1 where id = %1").arg(todoListId[2]);
            if(!query.exec(sqlUpdate))
            {
                qDebug() << "update todoList error" << db.lastError();
            }
            if(ui->urgency3->text() != NULL)
            {
                ui->urgency3->setText("");
            }
        }
        else
        {
            QString sqlUpdate = QString("update Reminder set isCompleted = 0 where id = %1").arg(todoListId[2]);
            if(!query.exec(sqlUpdate))
            {
                qDebug() << "update todoList error" << db.lastError();
            }
        }
    }
}

void Widget::on_reminder4_clicked()
{
    if(ui->reminder4->text() != NULL)
    {
        QSqlQuery query;
        if(ui->reminder4->isChecked())
        {
            QString sqlUpdate = QString("update Reminder set isCompleted = 1 where id = %1").arg(todoListId[3]);
            if(!query.exec(sqlUpdate))
            {
                qDebug() << "update todoList error" << db.lastError();
            }
            if(ui->urgency4->text() != NULL)
            {
                ui->urgency4->setText("");
            }
        }
        else
        {
            QString sqlUpdate = QString("update Reminder set isCompleted = 0 where id = %1").arg(todoListId[3]);
            if(!query.exec(sqlUpdate))
            {
                qDebug() << "update todoList error" << db.lastError();
            }
        }
    }
}

void Widget::on_reminder5_clicked()
{
    if(ui->reminder5->text() != NULL)
    {
        QSqlQuery query;
        if(ui->reminder5->isChecked())
        {
            QString sqlUpdate = QString("update Reminder set isCompleted = 1 where id = %1").arg(todoListId[4]);
            if(!query.exec(sqlUpdate))
            {
                qDebug() << "update todoList error" << db.lastError();
            }
            if(ui->urgency5->text() != NULL)
            {
                ui->urgency5->setText("");
            }
        }
        else
        {
            QString sqlUpdate = QString("update Reminder set isCompleted = 0 where id = %1").arg(todoListId[4]);
            if(!query.exec(sqlUpdate))
            {
                qDebug() << "update todoList error" << db.lastError();
            }
        }
    }
}

void Widget::on_reminder6_clicked()
{
    if(ui->reminder6->text() != NULL)
    {
        QSqlQuery query;
        if(ui->reminder6->isChecked())
        {
            QString sqlUpdate = QString("update Reminder set isCompleted = 1 where id = %1").arg(todoListId[5]);
            if(!query.exec(sqlUpdate))
            {
                qDebug() << "update todoList error" << db.lastError();
            }
            if(ui->urgency6->text() != NULL)
            {
                ui->urgency6->setText("");
            }
        }
        else
        {
            QString sqlUpdate = QString("update Reminder set isCompleted = 0 where id = %1").arg(todoListId[5]);
            if(!query.exec(sqlUpdate))
            {
                qDebug() << "update todoList error" << db.lastError();
            }
        }
    }
}


void Widget::checkKeys()
{
    QList<uint8_t> pinsToCheck = {15, 104, 114}; // 检测的按键引脚,分别对应GPIO0_B7,GPIO3_B0,GPIO3_C2
        QList<uint8_t> pressed = gpio->KeyValGet(pinsToCheck);

        if (!pressed.isEmpty()) {
            pendingKeys = pressed;  // 记录可能按下的按键
            debounceTimer->start(10); // 启动消抖定时器
        }
}

void Widget::debounceCheck()
{
    QList<uint8_t> confirmed = gpio->KeyValGet(pendingKeys);

    if (!confirmed.isEmpty()) {
        qDebug() << "Confirmed keys pressed:" << confirmed;

        for (uint8_t pin : confirmed) {
            if (pin == 15) {
                qDebug() << "Button 15 pressed!" << endl;
            }
            if (pin == 104) {
                qDebug() << "Button 104 pressed!" << endl;
            }
            if (pin == 114) {
                qDebug() << "Button 114 pressed!" << endl;
            }
        }
    }

    pendingKeys.clear(); // 清空待确认按键
}
