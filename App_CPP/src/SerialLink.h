#pragma once
// USB-serial link to the ESP32 (or the in-process simulator).
// Runs on the GUI thread with QSerialPort's async readyRead — no worker
// thread, so the reader and writer can never race (the Python version wrote
// from the GUI thread while a QThread was reading the same pyserial port).
#include <QElapsedTimer>
#include <QObject>
#include <QSerialPort>
#include <QTimer>
#include <memory>

class DeviceSimulator;

class SerialLink : public QObject
{
    Q_OBJECT
public:
    static const QString SIM_PORT;     // pseudo port name for the simulator

    explicit SerialLink(QObject* parent = nullptr);
    ~SerialLink() override;

    void open(const QString& port, int baud);
    void close();
    void reconnect();                  // reopen last port (auto-reconnect)
    bool isOpen() const { return m_open; }
    QString portName() const { return m_lastPort; }
    void send(const QString& cmd);

signals:
    void lineReceived(const QString& line);
    void connectionChanged(bool connected);
    void errorOccurred(const QString& msg);
    void packetRate(int perSecond);
    void sent(const QString& cmd);

private:
    void onReadyRead();
    void handleLine(const QString& line);

    QSerialPort                      m_port;
    std::unique_ptr<DeviceSimulator> m_sim;
    QByteArray m_buf;
    bool       m_open = false;
    bool       m_ready = false;        // settle delay done
    QString    m_lastPort;
    int        m_lastBaud = 115200;
    int        m_pktCount = 0;
    QTimer     m_rateTimer;
};
