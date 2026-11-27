#include "SerialLink.h"
#include "DeviceSimulator.h"

const QString SerialLink::SIM_PORT = "SIMULATOR";

SerialLink::SerialLink(QObject* parent) : QObject(parent)
{
    connect(&m_port, &QSerialPort::readyRead, this, &SerialLink::onReadyRead);
    connect(&m_port, &QSerialPort::errorOccurred, this, [this](QSerialPort::SerialPortError e) {
        if (e == QSerialPort::NoError || !m_open) return;
        if (e == QSerialPort::ResourceError || e == QSerialPort::PermissionError ||
            e == QSerialPort::DeviceNotFoundError) {
            emit errorOccurred("Lost: " + m_port.errorString());
            close();
        }
    });
    m_rateTimer.setInterval(1000);
    connect(&m_rateTimer, &QTimer::timeout, this, [this] {
        emit packetRate(m_pktCount);
        m_pktCount = 0;
    });
}

SerialLink::~SerialLink() { close(); }

void SerialLink::open(const QString& portName, int baud)
{
    if (m_open) close();
    m_lastPort = portName;
    m_lastBaud = baud;
    m_buf.clear();
    m_pktCount = 0;

    if (portName == SIM_PORT) {
        m_sim = std::make_unique<DeviceSimulator>();
        connect(m_sim.get(), &DeviceSimulator::lineReceived, this, &SerialLink::handleLine);
        m_open = true;
        m_ready = true;
        m_sim->start();
        m_rateTimer.start();
        emit connectionChanged(true);
        return;
    }

    m_port.setPortName(portName);
    m_port.setBaudRate(baud);
    m_port.setDataBits(QSerialPort::Data8);
    m_port.setParity(QSerialPort::NoParity);
    m_port.setStopBits(QSerialPort::OneStop);
    m_port.setFlowControl(QSerialPort::NoFlowControl);
    if (!m_port.open(QIODevice::ReadWrite)) {
        emit errorOccurred(m_port.errorString());
        emit connectionChanged(false);
        return;
    }
    // Do NOT reset the ESP32 on connect: with both lines de-asserted the
    // auto-program circuit keeps EN high, so the board keeps running.
    m_port.setDataTerminalReady(false);
    m_port.setRequestToSend(false);
    m_open = true;
    m_ready = false;
    m_rateTimer.start();
    // brief settle so any pending banner drains, then flush → clean slate
    QTimer::singleShot(300, this, [this] {
        if (!m_open) return;
        m_port.clear();
        m_buf.clear();
        m_ready = true;
        emit connectionChanged(true);
    });
}

void SerialLink::close()
{
    if (!m_open) return;
    m_open = false;
    m_ready = false;
    m_rateTimer.stop();
    if (m_sim) { m_sim->stop(); m_sim.reset(); }
    if (m_port.isOpen()) m_port.close();
    emit connectionChanged(false);
}

void SerialLink::reconnect()
{
    if (!m_open && !m_lastPort.isEmpty()) open(m_lastPort, m_lastBaud);
}

void SerialLink::send(const QString& cmd)
{
    if (!m_open) return;
    if (m_sim) {
        emit sent(cmd);
        // deliver after the current call stack, like a real device would
        QTimer::singleShot(0, m_sim.get(), [s = m_sim.get(), cmd] { s->write(cmd); });
        return;
    }
    if (m_port.write((cmd + "\n").toUtf8()) < 0)
        emit errorOccurred("Write: " + m_port.errorString());
    else
        emit sent(cmd);
}

void SerialLink::onReadyRead()
{
    m_buf.append(m_port.readAll());
    if (!m_ready) { if (m_buf.size() > 65536) m_buf.clear(); return; }
    int nl;
    while ((nl = m_buf.indexOf('\n')) >= 0) {
        const QByteArray raw = m_buf.left(nl);
        m_buf.remove(0, nl + 1);
        const QString line = QString::fromUtf8(raw).trimmed();
        if (!line.isEmpty()) handleLine(line);
    }
    if (m_buf.size() > 65536) m_buf.clear();   // garbage with no newline
}

void SerialLink::handleLine(const QString& line)
{
    if (line.startsWith("P:")) ++m_pktCount;
    emit lineReceived(line);
}
