# 记忆守护墙

#### 介绍
嵌入式比赛项目,由笔者负责软件部分，两位队友负责硬件与结构，现全部开源。

本项目采用一个ws63作为系统主控，采用**星型网络结构**，通过**SLE连接**部署在室内各处的端侧ws63开发板，通过SLE接收并处理端侧传来的数据，并且通过**WIFI联网**将处理的数据上传到华为云云端部署的服务器中，将**云端数据和本地设备数据实时同步**，同时支持云端网页接入ai大模型，为用户提供更**智能化的服务**。主控为rk3566以及ws63，之间通过串口进行通信。ws63除了担任本地星闪网关的角色，同时集成了**记忆训练游戏**，**个性化备忘录**等特色功能，为用户提供**记忆的恢复支持和加强巩固**，考虑到面向老年患者居多，主体采用语音交互或简单按键交互。rk3566作为屏幕和摄像头的驱动，支持家属录制视频并可**随时播放暖心视频安抚用户情绪**。家属可随时通过小程序或web网页访问云端服务器远程**查看设备状态**、**设置备忘录**或**接收报警通知**。

#### 系统框图

![系统框图](./pics/系统框图.png)

#### 电路各模块介绍

- 主控部分：

  主控采用的是小熊派的**H3863**开发板，搭载**W63**芯片，集 成星闪 **SLE** 无线通信模块，作为**星型网络的中心节点**，负责统筹各分布式端侧设备的数据交互与指令调度。其通过星闪协议与  WS63 开发板连接，接收毫米波雷达、RFID 模块、环境传感器 等采集的信息，同时将处理后的指令下发至对应设备 **RK3566** 处理器，协同驱动显示屏幕与摄像头，实现数据可视化与视频采集功能，是系统硬件架构中信息处理与通信协调的关键单元。

- 雷达模块

  **R60ABD1**毫米波雷达用于**监测人体姿态、呼吸、心率等**，其输出信号 需调理。先经过信号放大器对微弱的雷达回波信号进行放大，提 升信号强度，便于后续处理。再接入带通滤波器，滤除特定频率 范围外的干扰信号，确保只保留与人体监测相关的有效信号频段。 关键输入为毫米波雷达原始回波信号，经调理后输出放大且滤波 后的有效信号至主控模块进行处理。

- RFID检测模块

  RFID 标签读写采用的是 **UHF-E520 模组**，该模组体积小， 功耗低，识别距离远，并且可以多标签识别，搭配陶瓷天线以及 自己设计的外围电路，能够实现大范围，较远距离地标签识别功 能。以患者出门场景为例，若患者日常携带的工牌、药瓶等关键物品上粘贴有 RFID 标签，当患者靠近门口时，部署在门框内侧 的 RFID 模块会快速识别标签信息，判断物品是否被携带。 

  ![RFID模块pcb截图](./pics/RFID模块pcb截图.png)

- 加湿器、温湿度传感器和灯控制模块 

  加湿器模块用高频震荡（ 2.4MHz ）陶瓷片将水分子雾化成  1-5μm 微颗粒，通过电平信号调控雾化，配合温湿度传感器实现 闭环调控。温湿度传感器采用I2C接口通信，内置信号调理电路， 直接输出校准后的信号，使用方便。灯采用继电器进行控制，当 环境较暗是，能够用高电平信号来控制继电器的吸合，进而打开 灯。

- 电池充放电管理模块

  该模块采用**TP4056** 电池充放电管理芯片，能够给电池进行 充放电管理，同时搭配**FP6277XR-G1**芯片将电池输出的电压进 行升压达到5V，同时留有接口，端侧控制能够采集电压信号， 来计算电池电量，当电池电量较低时能够给予提醒。

  ![电源小板pcb](./pics/电源小板pcb.png)

#### 软件架构

软件架构采用分层设计，主要分为采集端，主控端，云端三部分

1. 端侧星闪网关 

   ![端侧软件框图](./pics/端侧软件框图.png)

   星闪网关的入口是sle_init()函数，在其中实现星闪服务的设备发现，连接回调，ssap服务注册。为实现星闪网关的client端连接管理多server 端功能，需要在每次调用 `connect_state_changed_cbk` 函数时执行 sle_start_seek(); 并且对于断链设备也需要在回调函数中删除配对` sle_remove_paired_remote_device(addr);`，以免造成断链设备上电时重连 设备时连接不上的情况。由于con_id是自增的，而发送sle写请求需要 con_id，所以针对被下令的设备的 con_id 值不一定，所以参考键值对设 计，创建一个全局二维数组。

   `uint8_t remote_addr_key[SLE_CONNNECT_MAX][2] = {0}; //创建键值对`，用来存储server 地址的最低位和 con_id，这样绑定在一起。

   SLE 的 notification 触发机制和蓝牙类似，对于同时到来的多个 server 的 notification，协议栈层将他们放入队列中依次触发回调函数。这样的话如 果有多个 server 发送 notification 的情况，就需要先将每一个到来的 notification 数据放入队列中，再单独调用线程处理。 

   **端侧设备于主控设备之间的通信帧结构 :**

   - 加湿器/灯光状态状态   0xAA 0x11（类型） 0x00(状态位)  0xFF
   - sntp 时间包  0xAA 0x33  ...八位数据......0xFF
   - 烟雾传感器电压数据   0xAA 0X22   0X00(ADC 电压值高位)     0X00(ADC 电压值低位） 0xFF
   - 雷达数值 0xAA 0x44  0x00(人体存在)  0x00(体动参数) 0x00（心率）  0x00（呼吸存在） 0x00（呼吸值） 0xFF
   - RFID : 0xAA 0x66 0x01(对应 5 个标签0x01 ~ 0x05 , 如果是 0xBB,则 是去判断已经识别到了多少个标签)  0xFF 

   **sever 不同 mac端地址:**

   - 烟雾传感: 0X01 0X02 0X03 0X04 0X05 0X01
   - 雷达模块:0x01 0x02 0x03 0x04 0x05 0x02
   - 温湿度传感器以及加湿器：0x01 0x02 0x03 0x04 0x05 0x03
   - RFID: 0x01 0x02 0x03 0x04 0x05 0x05 
   - 灯光: 0x01 0x02 0x03 0x04 0x05 0x06

2. 主控端WS63多线程任务

   ![主控端ws63](./pics/主控端ws63.png)

   WS63 采用 liteOS 实时操作系统，操作系统提供`#define app_run(func)  layer_initcall_def(func, run, "app_run")`定义系统初始化和启动的入口。主控 WS63 **一共开启五个线程**，分别为**星闪服务初始化**，**串口初始化**，**消息队列处理初始化**， **mqtt 服务初始化**，**网络时钟初始化**，每个任务使用`osal_kthread_create`创建线程 并且分配栈空间，`osal_kthread_set_priority `设置优先级，确保如消息队列处理的 高优先级任务优先相应，实现了任务调度的合理分配。

3. rk3566端ui界面显示

   ![ui界面显示](./pics/ui界面显示.png)

   使用 Qt 的 QWidget 类窗口，作为主界面的载体，在主函数中创建自定义 Widget 类实例化对象，并调用show()方法显示界面。在构造Widget父对象后， 会对子类成员依次进行构造，主要包含：

   - ui界面成员：

     ```c++
     ：Ui::Widget *ui; 
     ui->setupUi(this); 
     ```

   - 串口类成员：

     ```c++
     QSerialPort *serialPort; //Qt的串口类
     serialPort = new QSerialPort(this); 
     serialPort->setPortName("ttyS3");  //打开rk3566上一个串口设备
     serialPort->setBaudRate(115200);   //设置波特率115200
     serialPort->setStopBits(QSerialPort::StopBits::OneStop); //一位停止位 
     serialPort->setDataBits(QSerialPort::DataBits::Data8);   //八位数据位
     serialPort->setParity(QSerialPort::NoParity);            //无校验
     serialPort->setFlowControl(QSerialPort::NoFlowControl);  //不流控
     ```

   - 文件类成员：

     ```c++
     QFile file;
     ```

   - 定时器类成员：

     ```c++
     QTimer *timer = new Qtimer(this);
     ```

   - 播放器类成员：

     ```c++
     QMediaPlayer *pPlayer; 
     myPalyer *my_player; 
     //播放器设置 
     pPlayer = new QMediaPlayer(this); 
     //自定义播放类 
     my_player = new myPalyer(this);
     ```

   - 数据库类成员：

     ```c++
     QSqlDatabase db; 
     db = QSqlDatabase::addDatabase("QSQLITE"); 
     db.setDatabaseName("./database/memoryGame.db");
     ```

   - 备忘录类成员：

     ```c++
     reminderTimer = new QTimer(this); 
     connect(reminderTimer, 
     &Widget::checkReminders); 
     &QTimer::timeout, 
     reminderTimer->start(60 * 1000);  // 60 秒间隔 
     ```

   - 记忆训练类成员：

     ```c++
     game *gameUI = new game(this,serialPort,this);
     ```

   - 窗口管理类成员：

     ```c++
     QStackedLayout* m_stackedLayout; 
     m_stackedLayout = new QStackedLayout(this);
     ```

   - 多线程类成员：

     ```c++
     QProcess* process = new process(this); 
     QProcess *videoProcess = new process(this); 
     QProcess *audioProcess = new process(this);
     ```

4. 记忆训练功能

   ![](./pics/记忆训练.png)

   用户可以通过语音助手或按键切换至**记忆训练界面**，这时会调用 m_stackedLayout->setCurrentIndex(1);进入训练界面后可通过语音或按键选择**记忆问答功能或情景模拟功能**，记忆问答功能触发时会触发连接的槽函数·`void game::gameStart()`

   通过检测获取的问题 id 是否重复，如果重复则重新调用` getQuestionId(int  rowCount)；`  并且通过`showQuestion(int id)`显示题目 

   由于语音指令数据由主控WS63发送，而记忆训练功能是widget的子类成员， 所以在widget 串口处理中加入 default 设置，当没有在 widget 中处理时移交至 game 类处理

   最终问答训练结束触发`gameOver()；`显示正确率并进行语音播报鼓励。

   情景模拟部分进入时会触发相应槽函数，从数据库中获取购物清单 `void game::sceneStart()`

   获取购物清单也会进行 id 重复校验，并绑定不同界面不同栏显示的物品名称与 图标`void game::getShopList(int rowCount)`

   用户也可以通过按键与语音操作，并且在选择相应物品后离开界面  触发结束情景模拟槽函数，在结束情景模拟槽函数中校验是否完成购物清单，并 语音给出提醒与鼓励`void game::sceneFinish()`

5. 云端功能部分

   ![云端](./pics/云端.png)

   云端采用前后端分离架构：

   前端主要四部分核心界面:

   1. index.html

      功能 ：实时监控用户生理数据（呼吸、心率、温湿度等），展示动态折线图。 

      技术实现 ：  WebSocket 实时接收传感器数据

      Chart.js 绘制动态图表（envChart 和 humanChart）

      定时刷新（每30秒拉取历史数据更新图表）

      导航入口 ：跳转至提醒管理、题目管理、视频上传页面

   2. reminder.html （智能提醒管理）

      功能 ：增删改查提醒事项（ID、内容、触发时间、重复类型、 完成状态）

      技术实现 ：  动态表格渲染（通过 /reminders 接口获取数据）

      表单提交新增提醒，支持编辑和删除操作 

      状态同步：定时轮询后端（每10秒）保持数据一致性

   3. question.html （认知训练题库管理）

      功能 ：配置记忆训练题目（推测功能，代码片段不完整）

      技术实现 : 题目增删改查接口（需结合后端 /questions 路由）

   4. upload.html （视频上传）

      功能 ：上传视频文件并存储至服务器。  

      技术实现 ：  使用 Multer 处理文件上传（限制200MB大小）

   后端基于 **Node.js + Express** 构建，采用轻量级设计，主要服务于传感器数据实时通信、提醒任务管理、文件上传及数据库持久化。

   1. 核心框架与依赖

      - Express ：Web框架，处理HTTP请求与路由
      - WebSocket ：实时通信（如传感器数据推送）
      - SQLite ：轻量级关系型数据库，存储提醒、传感器数据、题目等
      - Multer ：文件上传中间件
      - CORS ：跨域资源共享支持

   2. 核心代码部分 

      - 传感器数据处理管道

      - WebSocket 实时服务

      - 设备控制指令队列 
      - 视频处理流

   3. 数据库设计

      以传感器数据表为例：

      ```sqlite
      CREATE TABLE SensorData ( 
      id INTEGER PRIMARY KEY,    			//id
      temperature REAL NOT NULL, 			//温度
      humidity REAL NOT NULL, 			//湿度
      presence BOOLEAN NOT NULL, 			//人体存在
      movement INTEGER NOT NULL, 			//运动特征
      breathing REAL NOT NULL, 			//呼吸特征
      heart_rate REAL NOT NULL, 			//心率
      smoke_level TEXT NOT NULL, 			//烟雾浓度
      humidifier_status TEXT NOT NULL, 	//加湿器状态
      light_status TEXT NOT NULL, 		//灯光状态
      timestamp 							//上传时间
      DATETIME NOT NULL DEFAULT 			//日期
      CURRENT_TIMESTAMP 					
      ); 
      CREATE INDEX idx_timestamp ON SensorData(timestamp 
      DESC);
      ```

      

#### 使用说明

代码结构

- ```
  code/3863源码/
  ```

  : 包含嵌入式设备服务器和客户端代码，按组件组织：

  - `server_ADC/`: 烟雾传感器
  - `server_key/`: 星闪sle无线按键
  - `server_LED/`: 温湿度传感器
  - `server_light/`: 灯光控制
  - `server_RFID/`: RFID模块
  - `server_Serial/`: 雷达模块
  - `sle_client/`: 星闪客户端（包含HTTP和WiFi连接）

- ```
  code/云端代码/
  ```

  : 包含云端服务代码：

  - `后端代码/`: Node.js后端（数据库、服务器逻辑）
  - `前端代码/`: 前端HTML页面（主界面、问题、提醒、上传页面）

- ```
  code/3566——Qt源码/
  ```

  : 包含Qt应用程序源代码：

  - 主程序文件（如`game.cpp`, `widget.cpp`等）
  - 资源文件（`icons/`和`pics/`目录包含图标和图片）

- ```
  code/语音源码/
  ```

  :包含ASPRO语音模块的代码



#### 成品图

主控端为半成品图，完整外壳成品待补充ing：

![主控](./pics/主控.png)

端侧设备图

![端侧设备](./pics/端侧设备.png)

云端效果图

![云端效果图](./pics/云端效果图.png)

#### 参与贡献

1.  Fork 本仓库
2.  新建 Feat_xxx 分支
3.  提交代码
4.  新建 Pull Request


#### 特技

1.  使用 Readme\_XXX.md 来支持不同的语言，例如 Readme\_en.md, Readme\_zh.md
2.  Gitee 官方博客 [blog.gitee.com](https://blog.gitee.com)
3.  你可以 [https://gitee.com/explore](https://gitee.com/explore) 这个地址来了解 Gitee 上的优秀开源项目
4.  [GVP](https://gitee.com/gvp) 全称是 Gitee 最有价值开源项目，是综合评定出的优秀开源项目
5.  Gitee 官方提供的使用手册 [https://gitee.com/help](https://gitee.com/help)
6.  Gitee 封面人物是一档用来展示 Gitee 会员风采的栏目 [https://gitee.com/gitee-stars/](https://gitee.com/gitee-stars/)
