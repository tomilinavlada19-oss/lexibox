#include "mainwindow.h"

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QLocale>
#include <QLockFile>
#include <QMessageBox>
#include <QStandardPaths>

#ifdef Q_OS_UNIX
#include <sys/file.h>
#endif

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    app.setApplicationName("LexiBox");
    QLocale::setDefault(QLocale(QLocale::Russian, QLocale::Russia));

    const auto folder = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (folder.isEmpty() || !QDir().mkpath(folder)) {
        QMessageBox::critical(nullptr, "LexiBox", QStringLiteral("Не удалось открыть каталог данных."));
        return 1;
    }
    const auto lockPath = QDir(folder).filePath("cards.lock");
#ifdef Q_OS_UNIX
    // The kernel releases this lock when a container stops, even after SIGKILL.
    QFile lock(lockPath);
    const bool locked = lock.open(QIODevice::ReadWrite) && flock(lock.handle(), LOCK_EX | LOCK_NB) == 0;
#else
    QLockFile lock(lockPath);
    lock.setStaleLockTime(0);
    const bool locked = lock.tryLock(0);
#endif
    if (!locked) {
        QMessageBox::critical(nullptr, "LexiBox",
                              QStringLiteral("Закройте другой экземпляр LexiBox или проверьте доступ к каталогу данных."));
        return 1;
    }
    CardStore store(QDir(folder).filePath("cards.json"));
    const auto error = store.load();
    MainWindow window(store);
    window.show();
    if (!error.isEmpty())
        QMessageBox::critical(&window, "LexiBox", error + "\n" + store.path());
    return app.exec();
}
