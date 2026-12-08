// The uqportal binary (UQPORTAL_BIN) started when the session's compositor is gone or going:
// it must leave without aborting, so uQ records no crash.
#include <QDir>
#include <QFile>
#include <QProcess>
#include <QTemporaryDir>
#include <QTest>

#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#include <cstring>
#include <thread>

namespace {

/// A compositor that is closing: its socket takes connections and hangs up on each at once.
class ClosingCompositor {
public:
    explicit ClosingCompositor(const QString &path)
    {
        const QByteArray bytes = QFile::encodeName(path);
        sockaddr_un addr{};
        addr.sun_family = AF_UNIX;
        std::memcpy(addr.sun_path, bytes.constData(), size_t(bytes.size()));
        m_fd = ::socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
        if (m_fd < 0 || ::bind(m_fd, reinterpret_cast<sockaddr *>(&addr), sizeof addr) != 0 || ::listen(m_fd, 8) != 0)
            return;
        m_thread = std::thread([fd = m_fd] {
            for (int c; (c = ::accept(fd, nullptr, nullptr)) >= 0;)
                ::close(c);
        });
    }
    ~ClosingCompositor()
    {
        ::shutdown(m_fd, SHUT_RDWR);
        if (m_thread.joinable())
            m_thread.join();
        ::close(m_fd);
    }
    bool ok() const { return m_thread.joinable(); }

private:
    int m_fd = -1;
    std::thread m_thread;
};

struct Run {
    int code = -1;
    QProcess::ExitStatus status = QProcess::CrashExit;
    QString err;
};

Run runUqportal(const QStringList &args, const QTemporaryDir &dir, const QString &wayland)
{
    QProcessEnvironment env;
    env.insert(QStringLiteral("PATH"), qEnvironmentVariable("PATH"));
    env.insert(QStringLiteral("HOME"), dir.path());
    env.insert(QStringLiteral("LANG"), QStringLiteral("C.UTF-8"));
    env.insert(QStringLiteral("XDG_RUNTIME_DIR"), dir.filePath(QStringLiteral("run")));
    env.insert(QStringLiteral("XDG_STATE_HOME"), dir.filePath(QStringLiteral("state")));
    env.insert(QStringLiteral("WAYLAND_DISPLAY"), wayland);
    env.insert(QStringLiteral("QT_QPA_PLATFORM"), QStringLiteral("wayland"));
    env.insert(QStringLiteral("DBUS_SESSION_BUS_ADDRESS"), QStringLiteral("unix:path=/nonexistent"));
    QProcess p;
    p.setProcessEnvironment(env);
    p.start(qEnvironmentVariable("UQPORTAL_BIN"), args);
    if (!p.waitForFinished(20000))
        p.kill();
    return {p.exitCode(), p.exitStatus(), QString::fromLocal8Bit(p.readAllStandardError())};
}

bool noCrashRecorded(const QTemporaryDir &dir)
{
    return QDir(dir.filePath(QStringLiteral("state/uq/crashes"))).isEmpty();
}

} // namespace

class TstNoScreen : public QObject {
    Q_OBJECT
private slots:
    void initTestCase()
    {
        if (qEnvironmentVariableIsEmpty("UQPORTAL_BIN"))
            QSKIP("UQPORTAL_BIN names no uqportal binary");
    }
    void serviceLeavesWhenTheSocketIsGone()
    {
        QTemporaryDir dir;
        QVERIFY(QDir(dir.path()).mkpath(QStringLiteral("run")));
        const Run r = runUqportal({QStringLiteral("service")}, dir, QStringLiteral("wayland-9"));
        QCOMPARE(r.status, QProcess::NormalExit);
        QCOMPARE(r.code, 0);
        QVERIFY2(r.err.contains(QLatin1String("not starting")), qPrintable(r.err));
        QVERIFY(noCrashRecorded(dir));
    }
    void serviceLeavesWhenTheCompositorIsClosing()
    {
        QTemporaryDir dir;
        QVERIFY(QDir(dir.path()).mkpath(QStringLiteral("run")));
        ClosingCompositor compositor(dir.filePath(QStringLiteral("run/wayland-9")));
        QVERIFY(compositor.ok());
        const Run r = runUqportal({QStringLiteral("service")}, dir, QStringLiteral("wayland-9"));
        QCOMPARE(r.status, QProcess::NormalExit);
        QCOMPARE(r.code, 0);
        QVERIFY2(r.err.contains(QLatin1String("the window system didn't start")), qPrintable(r.err));
        QVERIFY(noCrashRecorded(dir));
    }
    void fileManagerFailsWithoutCrashing()
    {
        QTemporaryDir dir;
        QVERIFY(QDir(dir.path()).mkpath(QStringLiteral("run")));
        ClosingCompositor compositor(dir.filePath(QStringLiteral("run/wayland-9")));
        QVERIFY(compositor.ok());
        const Run r = runUqportal({dir.path()}, dir, QStringLiteral("wayland-9"));
        QCOMPARE(r.status, QProcess::NormalExit);
        QCOMPARE(r.code, 1);
        QVERIFY(noCrashRecorded(dir));
    }
};

QTEST_GUILESS_MAIN(TstNoScreen)
#include "tst_noscreen.moc"
