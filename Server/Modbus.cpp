#include "Modbus.h"

ModbusServerThread::ModbusServerThread(QObject* parent)
    : QObject{ parent }
{}

void ModbusServerThread::init()
{
    server = new QTcpServer(this);
    //开启本地监听
    if (server->listen(QHostAddress::Any, 502)) {
        qDebug() << "[Server] 成功在子线程启动监听，端口: 502";
        connect(server, &QTcpServer::newConnection, this, &ModbusServerThread::onNewConnection);
    }
    else
    {
        qDebug() << "[Server] 启动监听失败，错误原因:" << server->errorString();
    }
}

void ModbusServerThread::backParam(quint16 data, char idHigh, char idLow)
{
    QByteArray ba;
    ba.resize(11);
    //事物处理标识符
    ba[0] = idHigh;
    ba[1] = idLow;
    //固定的协议标识符，Modbus协议：0000
    ba[2] = 0x00;
    ba[3] = 0x00;
    //长度
    ba[4] = 0x00;
    ba[5] = 0x05;
    //单位标识符
    ba[6] = 0x01;
    //功能码
    ba[7] = 0x04;
    //字节数
    ba[8] = 0x02;
    //寄存器值
    ba[9] = (data >> 8) & 0xFF;//提取高8位
    ba[10] = data & 0xFF;//提取低8位

    //发送响应报文
    if (clientSocket && clientSocket->isOpen()) {
        clientSocket->write(ba);
        clientSocket->flush();

        qDebug() << "[Server] 成功回发响应报文 (Hex):" << ba.toHex(' ').toUpper();
    }
    else
    {
        qDebug() << "[Server] 错误：尝试发送响应，但客户端未处于开启状态";
    }
}

void ModbusServerThread::onNewConnection()
{
    //捕获连入的客户端管道
    clientSocket = server->nextPendingConnection();

    if (clientSocket) {
        qDebug() << "[Server] 检测到新的客户端连入，客户端IP:"
            << clientSocket->peerAddress().toString()
            << "端口:" << clientSocket->peerPort();

        //只要客户端发请求，立刻去解析
        connect(clientSocket, &QTcpSocket::readyRead, this, &ModbusServerThread::parseData);

        connect(clientSocket, &QTcpSocket::disconnected, this, [this]() {
            qDebug() << "[Server] 客户端已断开连接。";
            });
    }
}

void ModbusServerThread::parseData()
{
    //安全检查
    if (!clientSocket)
    {
        qDebug() << "[Server] 警告：收到readyRead信号，但管道不存在";
        return;
    }

    //读取数据，存入全局缓存区
    m_buffer.append(clientSocket->readAll());

    //再对全局缓存区进行处理，这样可以避免半包问题
    while (m_buffer.size() >= 12) {

        //取出一个完整的请求
        QByteArray request = m_buffer.left(12);

        //从缓存区中把这已经处理的12个字节删掉
        m_buffer.remove(0, 12);

        qDebug() << "[Server] 成功取出一条完整请求报文(Hex):" << request.toHex(' ').toUpper();

        //提取核心字段
        char idHigh = request[0];//事务处理标识符高8位
        char idLow = request[1];//事务处理标识符低8位
        char functionCode = request[7];//功能码

        switch (functionCode) {
        case 0x04: {//读输入寄存器
            //生成550到850之间的随机整数（代表 55.0*C ~ 85.0*C）
            quint16 mockTemperature = QRandomGenerator::global()->bounded(550, 851);
            qDebug() << "[Server] 收到04读指令，准备回发模拟温度:" << mockTemperature / 10.0 << "*C";

            //调用返回参数函数
            backParam(mockTemperature, idHigh, idLow);
            break;
        }
        case 0x03: {//预留：读保持寄存器
            qDebug() << "[Server] 成功匹配到03功能码";
            //预留位
            break;
        }
        case 0x06: {//预留：写单个保持寄存器（控制设备启停等）
            qDebug() << "[Server] 成功匹配到06功能码";
            //预留位
            break;
        }
        default: {
            qDebug() << "[Server] 收到未知或者暂不支持的功能码:"
                << QString::number(functionCode, 16).toUpper();
            break;
        }
        }
    }
}
