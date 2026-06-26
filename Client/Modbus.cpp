#include "Modbus.h"

ModbusClientThread::ModbusClientThread(QObject* parent)
    : QObject{ parent }
{}

//初始化：
void ModbusClientThread::init()
{
    socket = new QTcpSocket(this);
    connect(socket, &QTcpSocket::readyRead, this, &ModbusClientThread::parseData);
    //将底层socket的状态转发给UI线程
    connect(socket, &QTcpSocket::connected, this, &ModbusClientThread::sig_connected);
    connect(socket, &QTcpSocket::disconnected, this, &ModbusClientThread::sig_disconnected);

    connect(socket, &QAbstractSocket::errorOccurred, this, [this](QAbstractSocket::SocketError error) {
        qDebug() << "[Client] 套接字发生错误，原因:" << socket->errorString() << " 错误码:" << error;
        });
    //C区轮询定时器
    m_pollTimer = new QTimer(this);
    connect(m_pollTimer, &QTimer::timeout, this, &ModbusClientThread::slot_timeoutSend);

    qDebug() << "[Client] 子线程网络模块初始化完毕，等待连接指令...";
}

//接收到UI的连接指令：
void ModbusClientThread::slot_connectDevice(const QString& ip, quint16 port)
{
    if (socket && socket->state() == QAbstractSocket::UnconnectedState) {
        qDebug() << "[Client] 准备连接到:" << ip << "端口:" << port;
        socket->connectToHost(ip, port);
    }
}

//接收到UI的断开指令：
void ModbusClientThread::slot_disconnectDevice()
{
    if (socket && socket->state() != QAbstractSocket::UnconnectedState) {
        qDebug() << "[Client] 正在断开连接...";
        socket->disconnectFromHost();
    }
}

//解析数据：
void ModbusClientThread::parseData()
{
    //安全检查
    if (!socket)
        return;

    //将新收到的数据追加到全局缓存区
    m_buffer.append(socket->readAll());

    //读输入寄存器响应报文最少9个字节
    while (m_buffer.size() >= 9) {

        //提取数据部分的字节数
        char bitNum = m_buffer[8];

        //计算这个完整的响应包的长度
        int totalLength = 9 + bitNum;

        //关键判定：缓存区里的数据，是否够一个完整包的长度
        if (m_buffer.size() < totalLength) {
            //如果不够，说明发生了“拆包”，后半截还在网线上没传过来
            //直接break跳出循环保留现有数据，等下一次readyRead触发时再拼凑
            break;
        }

        //取出一个完整的报文
        QByteArray backpack = m_buffer.left(totalLength);

        //从缓存区中把这已经取出的报文删掉
        m_buffer.remove(0, totalLength);

        qDebug() << "[Client] 成功取出一条服务端响应报文(Hex):" << backpack.toHex(' ').toUpper();

        //提取核心字段
        char idHigh = backpack[0];
        char idLow = backpack[1];
        char functionCode = backpack[7];

        if (idHigh == 0x00 && idLow == 0x01)//核对事务处理标识符
        {
            switch (functionCode) {
            case 0x04: {
                QByteArray data = backpack.mid(9, bitNum);
                qDebug() << "[Client] 成功匹配04功能码，提取纯数据(Hex):" << data.toHex(' ').toUpper();
                //转换数据
                processRawData(data); 
                break;
            }
            case 0x03: {
                qDebug() << "[Client] 成功匹配到03功能码";
                break;
            }
            case 0x06: {
                qDebug() << "[Client] 成功匹配到06功能码";
                break;
            }
            default: {
                qDebug() << "[Client] 收到下位机暂不支持的功能码:"
                    << QString::number(functionCode, 16).toUpper();
                break;
            }
            }
        }
        else
        {
            qDebug() << "[Client] 标识符错误，无效响应报文";
        }
    }
}

//转换数据：
void ModbusClientThread::processRawData(const QByteArray& rawData)
{
    //容错判断：确保至少有2个字节（1个寄存器的数据）
    if (rawData.size() < 2) {
        qDebug() << "[Client] 数据长度不足，无法解析温度";
        return;
    }

    //字节拼接
    quint8 highByte = rawData.at(0);
    quint8 lowByte = rawData.at(1);

    //用位运算把两个8位拼成一个16位整数
    quint16 rawTemp = (highByte << 8) | lowByte;

    //数据转换：下位机发来的是放大10倍的整数，还原成小数
    double m_temp = rawTemp / 10.0;

    qDebug() << "[Client] 解析成功！当前温度:" << m_temp << "℃";

    emit sig_valueUpdatedA(m_temp);
    emit sig_valueUpdatedB(m_temp);
}

//Modbus参数：
void ModbusClientThread::readParams(char hostId, char funcCode,  quint16 address, quint16 cacheNum)
{
    //缓存最新的UI参数，供定时器到期时随时调用
    m_hostId = hostId;
    m_funcCode = funcCode;
    m_address = address;
    m_cacheNum = cacheNum;

    qDebug() << QString("[Client] 收到新参数 站号:%1 功能码:%2 地址:%3 数量:%4")
        .arg((int)m_hostId).arg((int)m_funcCode).arg(m_address).arg(m_cacheNum);
}

//C区：发送报文
//开启发送报文：
void ModbusClientThread::slot_startPolling(int intervalMs)
{
    if (m_pollTimer && !m_pollTimer->isActive()) {
        m_pollTimer->start(intervalMs);
        qDebug() << "[Client] 子线程轮询已启动，周期:" << intervalMs << "ms";
    }
}

//停止发送请求报文：
void ModbusClientThread::slot_stopPolling()
{
    if (m_pollTimer && m_pollTimer->isActive()) {
        m_pollTimer->stop();
        qDebug() << "[Client] 子线程轮询已停止";
    }
}

//超时就发送请求报文：
void ModbusClientThread::slot_timeoutSend()
{
    //安全检查：如果网络还没连上，直接退出，不发包
    if (!socket || socket->state() != QAbstractSocket::ConnectedState) {
        return;
    }

    QByteArray ba;
    ba.resize(12);
    //事务处理标识符
    ba[0] = 0x00;
    ba[1] = 0x01;//01代表读取第1段报文
    //固定的协议标识符，Modbus协议：0000
    ba[2] = 0x00;
    ba[3] = 0x00;
    //长度
    ba[4] = 0x00;
    ba[5] = 0x06;
    //单位标识符(从机地址)
    ba[6] = m_hostId;
    //功能码
    ba[7] = m_funcCode;
    //寄存器起始地址
    ba[8] = (m_address >> 8) & 0xFF;
    ba[9] = m_address & 0xFF;
    //寄存器数量
    ba[10] = (m_cacheNum >> 8) & 0xFF;
    ba[11] = m_cacheNum & 0xFF;//输入寄存器中一个寄存器是两个字节

    //发送报文
    socket->write(ba);
    socket->flush();

    qDebug() << "[Client] 定时发送报文:" << ba.toHex(' ');
}

