#include "mainwindow.h"

#include <QDialog>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QPushButton>
#include <QTabWidget>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QTimer>
#include <QtTest>

class MainWindowTest : public QObject {
    Q_OBJECT

private slots:
    void reviewFlow()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        CardStore store(directory.filePath("cards.json"));
        const auto today = QDate::currentDate();
        QVERIFY(store.load().isEmpty());
        QVERIFY(store.add({"uno", QStringLiteral("один"), "Numero uno."}, today).isEmpty());
        QVERIFY(store.add({"dos", QStringLiteral("два"), "Numero dos."}, today).isEmpty());
        const auto first = store.cards().at(0).id;
        const auto second = store.cards().at(1).id;

        MainWindow window(store);
        window.show();
        auto *start = window.findChild<QPushButton *>("start");
        auto *reveal = window.findChild<QPushButton *>("reveal");
        auto *remember = window.findChild<QPushButton *>("remember");
        auto *again = window.findChild<QPushButton *>("again");
        auto *answer = window.findChild<QLabel *>("answer");
        auto *prompt = window.findChild<QLabel *>("prompt");
        QVERIFY(start && reveal && remember && again && answer && prompt);
        QVERIFY(start->isVisible());
        QTest::mouseClick(start, Qt::LeftButton);
        QCOMPARE(prompt->text(), QStringLiteral("uno"));
        QVERIFY(!answer->isVisible());
        QVERIFY(!remember->isVisible());
        QTest::mouseClick(reveal, Qt::LeftButton);
        QVERIFY(answer->isVisible());
        QCOMPARE(answer->text(), QStringLiteral("один"));
        QTest::mouseClick(remember, Qt::LeftButton);
        QCOMPARE(store.find(first)->box, 2);
        QCOMPARE(prompt->text(), QStringLiteral("dos"));
        QVERIFY(!answer->isVisible());
        QTest::mouseClick(reveal, Qt::LeftButton);
        QTest::mouseClick(again, Qt::LeftButton);
        QCOMPARE(store.find(second)->due, today.addDays(1));
        QVERIFY(prompt->text().contains(QStringLiteral("Вспомнили 1 из 2")));
        QVERIFY(!start->isVisible());
    }

    void dictionarySearchAndCreation()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        CardStore store(directory.filePath("cards.json"));
        QVERIFY(store.load().isEmpty());
        MainWindow window(store);
        window.show();
        auto *tabs = window.findChild<QTabWidget *>("views");
        auto *samples = window.findChild<QPushButton *>("samples");
        auto *add = window.findChild<QPushButton *>("add");
        auto *search = window.findChild<QLineEdit *>();
        auto *table = window.findChild<QTableWidget *>("cards");
        QVERIFY(tabs && samples && add && search && table);
        tabs->setCurrentIndex(1);
        QTest::mouseClick(samples, Qt::LeftButton);
        QCOMPARE(table->rowCount(), 5);
        search->setText(QStringLiteral("ГАВАНЬ"));
        QCOMPARE(table->rowCount(), 1);
        QCOMPARE(table->item(0, 0)->text(), QStringLiteral("harbour"));
        search->clear();

        QTimer::singleShot(0, &window, [&] {
            auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!dialog)
                return;
            const auto fields = dialog->findChildren<QLineEdit *>();
            if (fields.size() == 3) {
                fields.at(0)->setText("bonjour");
                fields.at(1)->setText(QStringLiteral("здравствуйте"));
                const auto buttons = dialog->findChildren<QPushButton *>();
                for (auto *action : buttons) {
                    if (action->text() == QStringLiteral("Сохранить")) {
                        action->click();
                        return;
                    }
                }
            }
            dialog->reject();
        });
        QTest::mouseClick(add, Qt::LeftButton);
        QCOMPARE(store.cards().size(), 6);
        QCOMPARE(table->rowCount(), 6);
    }

    void screenshots()
    {
        const auto path = qEnvironmentVariable("LEXIBOX_SCREENSHOTS");
        if (path.isEmpty())
            return;
        QLocale::setDefault(QLocale(QLocale::Russian, QLocale::Russia));
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        CardStore store(directory.filePath("cards.json"));
        QVERIFY(store.load().isEmpty());
        QVERIFY(store.addExamples(QDate::currentDate()).isEmpty());
        MainWindow window(store);
        window.show();
        auto *tabs = window.findChild<QTabWidget *>("views");
        auto *start = window.findChild<QPushButton *>("start");
        auto *reveal = window.findChild<QPushButton *>("reveal");
        QVERIFY(tabs && start && reveal);
        QTest::mouseClick(start, Qt::LeftButton);
        QTest::mouseClick(reveal, Qt::LeftButton);
        QApplication::processEvents();
        QVERIFY(window.grab().save(path + "/review.png"));
        tabs->setCurrentIndex(1);
        QApplication::processEvents();
        QVERIFY(window.grab().save(path + "/library.png"));
    }
};

QTEST_MAIN(MainWindowTest)
#include "test_mainwindow.moc"
