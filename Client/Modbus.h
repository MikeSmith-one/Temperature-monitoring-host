#pragma once

#include <QByteArray>
#include <QObject>
#include <QTcpSocket>
#include <QDebug>
#include <QTimer>

class ModbusClientThread : public QObject
{
    Q_OBJECT
public:
    explicit ModbusClientThread(QObject* parent = nullptr);
    //初始化
    void init();
    //读参数
    void readParams(char hostId, char funcCode, quint16 address, quint16 cacheNum);
    //解包
    void parseData();
public slots:
    //C区：
    //处理跨线程的连接与断开指令
    void slot_connectDevice(const QString& ip, quint16 port);
    void slot_disconnectDevice();
    
    //供UI调用的开关轮询槽函数
    void slot_startPolling(int intervalMs);
    void slot_stopPolling();

private slots:
    //C区：
    //定时器超时发包槽函数
    void slot_timeoutSend();

signals:

    //A区：实时温度
    void sig_valueUpdatedA(double m_temp);
    
    //B区：实时温度
    void sig_valueUpdatedB(double m_temp);


    //C区：网络连接设置：
    //向UI汇报Socket状态的信号
    void sig_connected();
    void sig_disconnected();

private:
    //A区：
    QTimer* m_Chart = nullptr;

    //B区：
    QTimer* m_List = nullptr;

    //C区：
    //socket和全局缓存区
    QTcpSocket* socket = nullptr;
    QByteArray m_buffer;

    //C区：
    //子线程的定时器和参数缓存
    QTimer* m_pollTimer = nullptr;

    //参数缓存
    char m_hostId;//从ID (单元标识符)
    char m_funcCode;//功能码 (0x03 或 0x04)
    quint16 m_address;//起始地址
    quint16 m_cacheNum;//读取寄存器数量

    //数据转换
    void processRawData(const QByteArray& rawData);
};