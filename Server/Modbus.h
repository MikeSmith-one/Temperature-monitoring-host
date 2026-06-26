#pragma once


#include <QByteArray>
#include <QObject>
#include <QTcpSocket>
#include <QTcpServer>
#include <QRandomGenerator>
#include <QDebug>

class ModbusServerThread : public QObject
{
    Q_OBJECT
public:
    explicit ModbusServerThread(QObject* parent = nullptr);
    void init();
public slots:

    //打包参数返回
    void backParam(quint16 data, char idHigh, char idLow);

    void onNewConnection();//接收连接
    void parseData();//解包

private:
    QTcpServer* server  = nullptr;
    QTcpSocket* clientSocket  = nullptr;
    QByteArray m_buffer;//全局缓存区
};