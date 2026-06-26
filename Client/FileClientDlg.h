#pragma once

#include <QtWidgets/QWidget>
#include "ui_FileClientDlg.h"
#include "Modbus.h"
#include <QChart>
#include <QValueAxis>
#include <QLineSeries>

#include <QThread>
#include <QDateTime>

#include <QSqlDatabase>//连接和创建数据库
#include <QSqlQuery>//执行数据库语句
#include <QSqlError>
#include <QCoreApplication>//获取程序路径

#include <QFile>
#include <QTextStream>
#include <QMessageBox>

QT_BEGIN_NAMESPACE
namespace Ui { class FileClientDlgClass; };
QT_END_NAMESPACE

class FileClientDlg : public QWidget
{
    Q_OBJECT

public:
    FileClientDlg(QWidget *parent = nullptr);
    ~FileClientDlg();

    bool initDatabase();//初始化SQLite数据库的函数

signals:
    //C区：
    //发给子线程的控制开关信号
    void sig_startPolling(int intervalMs);//开始发送请求报文
    void sig_stopPolling();//停止发送请求报文

    //连接和断开控制信号
    void sig_sendConnectCmd(const QString& ip, quint16 port);
    void sig_sendDisconnectCmd();

    //Modbus参数设置信号
    void sig_setParams(char hostId, char funcCode, quint16 address, quint16 cacheNum);

private slots:
    //A区：
    void initChart(double value);//绘制图表

    //开始按钮相关槽函数（与B区和C区关联）
    void on_start_btn_clicked();

    //暂停按钮相关槽函数（与B区和C区关联）
    void on_pause_btn_clicked();

    //控制缩放
    void on_radio_normal_clicked();//正常模式
    void on_radio_zoomX_clicked();//X轴缩放
    void on_radio_zoomY_clicked();//Y轴缩放
    void on_radio_zoomXY_clicked();//X轴和Y轴同时缩放
    void on_btn_resetZoom_clicked();//还原

    //B区：
    void initList(double value);//加载列表

    void on_save_btn_clicked();//保存表内容

    void on_clean_btn_clicked();//清空表内容

    //C区：
    //Modbus参数设置按钮
    void on_Modbus_btn_clicked();

    //UI连接按钮自动关联槽函数
    //网络连接设置：
    void on_connect_btn_clicked();
    void on_disconnect_btn_clicked();

    //处理子线程状态反馈
    void slot_handleConnected();
    void slot_handleDisconnected();

    //保存日志按钮
    void on_save_log_clicked();

private:
    Ui::FileClientDlgClass *ui;

    //A区：
    QChart* m_chart = nullptr;//QChart指针
    QLineSeries* m_series;
    double m_xCount = 0.0;//X轴横向坐标进度计数器
    bool m_isZoomed = false;//标记当前是否处于手动缩放查看状态
    //两个轴对象指针
    QValueAxis * m_axisX = nullptr;
    QValueAxis * m_axisY = nullptr;
    //折线对象指针
    QLineSeries* m_lineSeries = nullptr;

    //C区：
    //线程指针
    QThread* m_workerThread = nullptr;
    ModbusClientThread* m_modbusClient = nullptr;
};

