#include "FileServer.h"

FileServer::FileServer(QObject* parent)
    : QObject(parent)
{
    //初始化线程
    m_workerThread = new QThread(this);//创建线程，指定父对象
    m_modbusServer = new ModbusServerThread;
    m_modbusServer->moveToThread(m_workerThread);

    connect(m_workerThread, &QThread::started, m_modbusServer, &ModbusServerThread::init);

    //启动线程
    m_workerThread->start();
}

FileServer::~FileServer()
{
    m_workerThread->quit();
    m_workerThread->wait();
    m_modbusServer->deleteLater();
    m_workerThread->deleteLater();
}

