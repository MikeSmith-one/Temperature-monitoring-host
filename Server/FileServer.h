#pragma once


#include <QTcpSocket>
#include <QThread>
#include <QObject>
#include "Modbus.h"

class FileServer : public QObject
{
    Q_OBJECT

public:
    FileServer(QObject* parent = nullptr);
    ~FileServer();

private:
    QThread* m_workerThread = nullptr;
    ModbusServerThread* m_modbusServer = nullptr;
};

