#include "FileClientDlg.h"

FileClientDlg::FileClientDlg(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::FileClientDlgClass())
{
    ui->setupUi(this);

    //*A区：lcd初始化
    ui->lcdNumber->setDigitCount(4);//显示位数
    ui->lcdNumber->setMode(QLCDNumber::Dec);//十进制
    ui->lcdNumber->setSegmentStyle(QLCDNumber::Flat);//显示方式

    //chartView初始化：
    //设置标题
    m_chart = new QChart;
    m_chart->setTitle("温度折线图");
    //隐藏图例
    m_chart->legend()->hide();
    //将图表设置到chartView
    ui->chartView->setChart(m_chart);

    //创建并初始化曲线
    m_series = new QLineSeries(this);
    m_chart->addSeries(m_series);

    //创建X轴 (时间)
    m_axisX = new QValueAxis;
    m_axisX->setTitleText("时间 (s)");
    m_axisX->setRange(0, 60);//初始可见范围设定为60秒
    m_axisX->setTickCount(7);//主刻度：10为一格，一共7个大刻度
    m_axisX->setMinorTickCount(4);//每两个大刻度之间均匀切出5个小格
    m_axisX->setLabelFormat("%d");//X轴标签只显示整数
    m_chart->addAxis(m_axisX, Qt::AlignBottom);
    m_series->attachAxis(m_axisX);

    //创建Y轴 (温度)
    m_axisY = new QValueAxis;
    m_axisY->setTitleText("温度 (°C)");
    m_axisY->setRange(0, 100);//设置温度范围
    m_axisY->setTickCount(6);//主刻度：20为一格，一共 6 个大刻度
    m_axisY->setMinorTickCount(1);//每两个大刻度中间加一条浅色细线
    m_axisY->setLabelFormat("%.1f");//保留一位小数
    m_chart->addAxis(m_axisY, Qt::AlignLeft);
    m_series->attachAxis(m_axisY);

    //开启抗锯齿
    ui->chartView->setRenderHint(QPainter::Antialiasing);

    //默认设置图表交互模式为：正常双击或拖拽不开启框选
    ui->chartView->setRubberBand(QChartView::NoRubberBand);

    //*B区：param_list初始化
    ui->param_list->setColumnCount(3);//设置3列：序号、时间、数值
    ui->param_list->setHorizontalHeaderLabels(QStringList() << "序号" << "接收时间" << "温度值(°C)");

    //让表格各列自动撑满控件宽度
    ui->param_list->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    //禁止双击修改表格内容
    ui->param_list->setEditTriggers(QAbstractItemView::NoEditTriggers);

    //*C区：网络连接设置
    //线程初始化：
    m_workerThread = new QThread(this);//创建线程，指定父对象
    m_modbusClient = new ModbusClientThread;
    m_modbusClient->moveToThread(m_workerThread);

    //线程启动时，初始化网络类
    connect(m_workerThread, &QThread::started, m_modbusClient, &ModbusClientThread::init);
    
    //UI指令投递到子线程
    connect(this, &FileClientDlg::sig_sendConnectCmd, m_modbusClient, &ModbusClientThread::slot_connectDevice);
    connect(this, &FileClientDlg::sig_sendDisconnectCmd, m_modbusClient, &ModbusClientThread::slot_disconnectDevice);

    //子线程状态反馈到UI
    connect(m_modbusClient, &ModbusClientThread::sig_connected, this, &FileClientDlg::slot_handleConnected);
    connect(m_modbusClient, &ModbusClientThread::sig_disconnected, this, &FileClientDlg::slot_handleDisconnected);

    //绑定子线程的定时器开启和关闭（开始发送请求报文和停止发送响应报文）
    connect(this, &FileClientDlg::sig_startPolling, m_modbusClient, &ModbusClientThread::slot_startPolling);
    connect(this, &FileClientDlg::sig_stopPolling, m_modbusClient, &ModbusClientThread::slot_stopPolling);

    //返回温度数据进行图表和列表的绘制和加载
    connect(m_modbusClient, &ModbusClientThread::sig_valueUpdatedA, this, &FileClientDlg::initChart);
    connect(m_modbusClient, &ModbusClientThread::sig_valueUpdatedB, this, &FileClientDlg::initList);

    //*C区：Modbus参数设置
    connect(this, &FileClientDlg::sig_setParams, m_modbusClient, &ModbusClientThread::readParams);

    //*C区：通信状态与日志
    //禁用日志框编辑功能：
    ui->status_log->setReadOnly(true);

    //*启动线程：
    m_workerThread->start();

    //*B区：初始化数据库
    initDatabase();
}

FileClientDlg::~FileClientDlg()
{
    delete ui;
    m_workerThread->quit();
    m_workerThread->wait();
    m_modbusClient->deleteLater();
    m_workerThread->deleteLater();
}

//*A区：实时温度图表
//图表绘制：
void FileClientDlg::initChart(double value)
{
    //同步更新数码管道
    ui->lcdNumber->display(value);

    //追加新点
    m_series->append(m_xCount, value);

    if (!m_isZoomed) {
        double currentRangeX = m_axisX->max() - m_axisX->min();//获取当前可视窗口的跨度

        if (m_xCount > m_axisX->max()) {
            //整个X轴窗口向右平移
            m_axisX->setRange(m_xCount - currentRangeX, m_xCount);
        }
    }

    //时间计数器累加
    m_xCount += double(ui->interval_set->value() / 1000);
}

//*A区：开启结束按钮
//开始按钮：
void FileClientDlg::on_start_btn_clicked()
{
    qDebug() << "[UI] 开始执行多并行初始化任务...";

    //C区：Modbus参数设置
    //获取轮询周期并通知子线程开启定时器（开始发送请求报文）
    int interval = ui->interval_set->value();
    emit sig_startPolling(interval);

    //A区：开启图表的绘制与加载
    qDebug() << "[UI] 数据图表视窗启动";

    //B区：列表的绘制与数据加载
    qDebug() << "[UI] 数据监控表格加载成功";

    //C区：日志的加载与打印
    ui->status_log->append(QDateTime::currentDateTime().toString("yyyy MM hh:mm:ss ") + " [系统] 启动实时监控成功.");

    //*防止误操作：

    //禁用开始按钮
    ui->start_btn->setEnabled(false);

    //启用暂停按钮
    ui->pause_btn->setEnabled(true);
}

//暂停按钮：
void FileClientDlg::on_pause_btn_clicked()
{
    qDebug() << "[UI] 暂停执行多并行初始化任务...";
    //*C区：Modbus参数设置
    //通知子线程关闭定时器（暂停发送请求报文）
    emit sig_stopPolling();

    //A区：开启图表的绘制与加载
    qDebug() << "[UI] 数据图表视窗暂停";

    //B区：列表的绘制与数据加载
    qDebug() << "[UI] 数据监控表格暂停";

    //C区：日志的加载与打印
    ui->status_log->append(QDateTime::currentDateTime().toString("yyyy MM hh:mm:ss ") + " [系统] 实时监控关闭.");

    //*防止误操作：

    //A区：启用开始按钮
    ui->start_btn->setEnabled(true);

    //A区：禁用暂停按钮
    ui->pause_btn->setEnabled(false);
}
//A区：控制图表缩放
//关闭框选缩放：
void FileClientDlg::on_radio_normal_clicked()
{
    ui->chartView->setRubberBand(QChartView::NoRubberBand);
    m_isZoomed = false;//恢复自动随时间滚屏
    qDebug() << "[Chart] 切换至正常随时间滚动模式";
}

//X轴缩放：
void FileClientDlg::on_radio_zoomX_clicked()
{
    ui->chartView->setRubberBand(QChartView::HorizontalRubberBand);
    m_isZoomed = true;//冻结自动滚屏
    qDebug() << "[Chart] 开启鼠标框选：仅缩放X轴";
}

//Y轴缩放：
void FileClientDlg::on_radio_zoomY_clicked()
{
    ui->chartView->setRubberBand(QChartView::VerticalRubberBand);
    m_isZoomed = true;//冻结自动滚屏
    qDebug() << "[Chart] 开启鼠标框选：仅缩放Y轴";
}

//X轴、Y轴同时缩放：
void FileClientDlg::on_radio_zoomXY_clicked()
{
    ui->chartView->setRubberBand(QChartView::RectangleRubberBand);
    m_isZoomed = true;//冻结自动滚屏
    qDebug() << "[Chart] 开启鼠标框选：双轴同时缩放";
}

//点击重置缩放按钮，一键还原视野：
void FileClientDlg::on_btn_resetZoom_clicked()
{
    //调用内置的重置视野函数
    m_chart->zoomReset();

    //如果当前处于“正常滚动”单选框下，允许恢复滚屏
    if (ui->radio_normal->isChecked()) {
        m_isZoomed = false;
        //把轴范围重新调整到最新的一段区间内
        if (m_xCount > 60) {
            m_axisX->setRange(m_xCount - 60, m_xCount);
        }
        else {
            m_axisX->setRange(0, 60);
        }
    }
    //重置完之后将上下限校准
    m_axisY->setRange(0, 100);
    qDebug() << "[Chart] 图表视口已重置";
}

//*B区：观察列表
//加载列表实时数据：
void FileClientDlg::initList(double value)
{
    //获取当前表格的总行数
    int currentRowCount = ui->param_list->rowCount();

    //在表格末尾追加新的一行
    ui->param_list->insertRow(currentRowCount);

    //创建对应的单元格数据项
    QTableWidgetItem* itemNo = new QTableWidgetItem(QString::number(currentRowCount + 1));
    QTableWidgetItem* itemTime = new QTableWidgetItem(QDateTime::currentDateTime().toString("MM dd hh:mm"));
    QTableWidgetItem* itemTemp = new QTableWidgetItem(QString::number(value, 'f', 2)); // 保留两位小数

    //文字居中对齐
    itemNo->setTextAlignment(Qt::AlignCenter);
    itemTime->setTextAlignment(Qt::AlignCenter);
    itemTemp->setTextAlignment(Qt::AlignCenter);

    //创建好的元素塞进对应的单元格
    ui->param_list->setItem(currentRowCount, 0, itemNo);
    ui->param_list->setItem(currentRowCount, 1, itemTime);
    ui->param_list->setItem(currentRowCount, 2, itemTemp);

    //随着数据变多，自动向下滚动，保证用户时刻看到最新的实时数据
    ui->param_list->scrollToBottom();
}

//创建数据库：
bool FileClientDlg::initDatabase()
{
    //加载SQLite驱动并在全局注册表中添加其连接名
    QSqlDatabase db = QSqlDatabase::addDatabase("QSQLITE", "temperature_data");

    //获取exe同级目录，并拼接数据库文件名
    QString dbPath = QCoreApplication::applicationDirPath() + "/temperature_data.db";
    db.setDatabaseName(dbPath);

    //打开数据库
    if (!db.open()) {
        qDebug() << "[DB] 无法打开/创建数据库:" << db.lastError().text();
        return false;
    }

    //创建数据表（如果不存在的话）
    QSqlQuery query(db);
    QString createTableSql = "CREATE TABLE IF NOT EXISTS temp_records ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT, "
        "recv_time TEXT, "
        "temperature REAL)";

    qDebug() << "[DB] 数据库文件路径:" << dbPath;

    //执行创建表语句
    if (!query.exec(createTableSql)) {
        qDebug() << "[DB] 创建表失败:" << query.lastError().text();
        return false;
    }

    qDebug() << "[DB] 数据库及数据表初始化成功！";

    return true;
}

//保存表按钮：
void FileClientDlg::on_save_btn_clicked()
{
    //从全局数据库连接注册表中获取对应的数据库连接
    QSqlDatabase db = QSqlDatabase::database("temperature_data");
    if (!db.isOpen()) {
        ui->status_log->append(QDateTime::currentDateTime().toString("yyyy-MM-dd hh:mm:ss ") + "保存失败：数据库未打开！");
        return;
    }
    //获取当前列表中数据的行数
    int rowCount = ui->param_list->rowCount();
    if (rowCount == 0) {
        ui->status_log->append(QDateTime::currentDateTime().toString("yyyy-MM-dd hh:mm:ss ") + "提示：当前列表中没有可保存的数据。");
        return;
    }

    //开启事务
    db.transaction();

    QSqlQuery query(db);
    //使用预处理在循环中更高效
    query.prepare("INSERT INTO temp_records (recv_time, temperature) VALUES (:time, :temp)");

    int successCount = 0;

    //遍历表格逐行提取并绑定数据
    for (int i = 0; i < rowCount; i++) {
        //0=序号，1=接收时间，2=温度
        QTableWidgetItem* timeItem = ui->param_list->item(i, 1);
        QTableWidgetItem* tempItem = ui->param_list->item(i, 2);

        if (timeItem && tempItem) {
            QString recvTime = timeItem->text();
            double tempVal = tempItem->text().toDouble();

            //绑定变量
            query.bindValue(":time", recvTime);
            query.bindValue(":temp", tempVal);

            if (query.exec()) {
                successCount++;
            }
            else {
                qDebug() << QString("[DB] 第 %1 行数据插入失败:").arg(i) << query.lastError().text();
            }
        }
    }

    //提交事务
    if (db.commit()) {
        //打印日志
        QString logMsg = QString("成功将 %1 条温度数据保存至本地SQLite数据库。").arg(successCount);
        ui->status_log->append(QDateTime::currentDateTime().toString("yyyy-MM-dd hh:mm:ss ") + logMsg);
        qDebug() << "[DB]" << logMsg;
    }
    else {
        db.rollback();//提交失败则回滚
        ui->status_log->append(QDateTime::currentDateTime().toString("yyyy-MM-dd hh:mm:ss ") + "数据库事务提交失败，已回滚。");
    }
}

//清空按钮：
void FileClientDlg::on_clean_btn_clicked()
{
    ui->param_list->clearContents();
    ui->param_list->setRowCount(0);
    qDebug() << "[UI] 数据监控监控表格已成功清空.";
}

//*C区：网络连接设置
//连接按钮：
void FileClientDlg::on_connect_btn_clicked()
{
    //从界面读取IP和端口
    QString ip = ui->hostIP->text().trimmed();
    quint16 port = ui->port_num->value();

    if (ip.isEmpty()) {
        qDebug() << "[UI] IP地址不能为空";
        return;
    }

    qDebug() << "[UI] 触发连接按钮，发送跨线程指令...";
    //发射信号，由底层的QTcpSocket去执行真正的连接动作
    emit sig_sendConnectCmd(ip, port);
}

//断开按钮：
void FileClientDlg::on_disconnect_btn_clicked()
{
    qDebug() << "[UI] 触发断开按钮，发送跨线程指令...";
    // 发射断开信号
    emit sig_sendDisconnectCmd();
}

//处理连接事物:
void FileClientDlg::slot_handleConnected()
{
    qDebug() << "[UI] 收到连接成功信号，更新界面控件状态";
    //将状态同步更新
    ui->status_log->append(QDateTime::currentDateTime().toString("yyyy MM hh:mm:ss ") + "Host连接成功.");
    //禁用连接相关输入，启用断开按钮
    ui->connect_btn->setEnabled(false);
    ui->hostIP->setEnabled(false);
    ui->port_num->setEnabled(false);
}

//处理断开事物:
void FileClientDlg::slot_handleDisconnected()
{
    qDebug() << "[UI] 收到断开连接信号，恢复界面控件状态";
    //将状态同步更新
    ui->status_log->append(QDateTime::currentDateTime().toString("yyyy MM hh:mm:ss ") + "Host连接断开.");
    //断开后，恢复初始状态
    ui->connect_btn->setEnabled(true);
    ui->hostIP->setEnabled(true);
    ui->port_num->setEnabled(true);

    //启用开始按钮
    ui->start_btn->setEnabled(true);

    //启用暂停按钮
    ui->pause_btn->setEnabled(true);
}

//*C区：Modbus参数设置
//确认按钮：
void FileClientDlg::on_Modbus_btn_clicked()
{
    //从界面读取参数
    //从站ID
    char hostId = static_cast<char>(ui->Unit_ID->value());

    //功能码
    QString typeText = ui->cache_type->currentText();
    char funcCode = static_cast<char>(typeText.left(2).toInt(nullptr, 16));

    //寄存器起始地址
    quint16 address = static_cast<quint16>(ui->start_point->value());

    //获取寄存器数量
    quint16 cacheNum = static_cast<quint16>(ui->cache_num->value());

    qDebug() << "[UI] 触发确认按钮，参数:"
        << " ID =" << (int)hostId
        << " 功能码 =" << QString::number(funcCode, 16)
        << " 起始地址 =" << address
        << " 数量 =" << cacheNum;

    //将读取到的参数通过信号传递给子线程
    emit sig_setParams(hostId, funcCode, address, cacheNum);
}

//*C区：通信状态与日志
//保存按钮：
void FileClientDlg::on_save_log_clicked()
{
    QString logText = ui->status_log->toPlainText();
    if (logText.isEmpty()) {
        QMessageBox::warning(this, "提示", "当前没有可保存的日志数据！");
        return;
    }

    //获取当前.exe运行的绝对路径目录
    QString exeDir = QCoreApplication::applicationDirPath();

    //自动按时间命名，防止文件覆盖
    QString fileName = QString("温度监控日志_%1.txt").arg(QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss"));
    QString savePath = exeDir + "/" + fileName;

    //实例化QFile并打开文件
    QFile file(savePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QMessageBox::critical(this, "错误", "无法保存文件！\n" + file.errorString());
        return;
    }

    //写入文本数据
    QTextStream out(&file);
    out << logText;

    //关闭文件释放资源
    out.flush();
    file.close();

    //成功提示
    QMessageBox::information(this, "保存成功", "运行日志已成功保存至：\n" + savePath);
}

