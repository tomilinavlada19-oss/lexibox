#include "mainwindow.h"

#include <QApplication>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSplitter>
#include <QTableWidget>
#include "test_directory.h"
#include <QtTest>

class MainWindowTest : public QObject {
    Q_OBJECT

private slots:
    void reviewFlow()
    {
        TestDirectory directory;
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
        auto *table = window.findChild<QTableWidget *>("cards");
        auto *search = window.findChild<QLineEdit *>("search");
        auto *add = window.findChild<QPushButton *>("add");
        auto *finish = window.findChild<QPushButton *>("finish");
        QVERIFY(start && reveal && remember && again && answer && prompt && table && search && add && finish);
        QVERIFY(table->isVisible());
        QVERIFY(!table->isColumnHidden(1));
        QVERIFY(!finish->isVisible());
        QVERIFY(start->isVisible());
        QTest::mouseClick(start, Qt::LeftButton);
        QCOMPARE(prompt->text(), QStringLiteral("uno"));
        QVERIFY(table->isVisible());
        QVERIFY(table->isColumnHidden(1));
        QVERIFY(!table->item(0, 1));
        QVERIFY(!add->isEnabled());
        QVERIFY(finish->isVisible());
        search->setText(QStringLiteral("один"));
        QCOMPARE(table->rowCount(), 0);
        search->clear();
        QVERIFY(!answer->isVisible());
        QVERIFY(!remember->isVisible());
        QTest::mouseClick(reveal, Qt::LeftButton);
        QVERIFY(answer->isVisible());
        QCOMPARE(answer->text(), QStringLiteral("один"));
        QVERIFY(table->isColumnHidden(1));
        QTest::mouseClick(remember, Qt::LeftButton);
        QCOMPARE(store.find(first)->box, 2);
        QCOMPARE(prompt->text(), QStringLiteral("dos"));
        QVERIFY(!answer->isVisible());
        QTest::mouseClick(reveal, Qt::LeftButton);
        QTest::mouseClick(again, Qt::LeftButton);
        QCOMPARE(store.find(second)->due, today.addDays(1));
        QVERIFY(prompt->text().contains(QStringLiteral("Вспомнили 1 из 2")));
        QVERIFY(!start->isVisible());
        QVERIFY(!table->isColumnHidden(1));
        QVERIFY(add->isEnabled());
        QVERIFY(!finish->isVisible());
    }

    void dictionarySearchAddAndDelete()
    {
        TestDirectory directory;
        QVERIFY(directory.isValid());
        CardStore store(directory.filePath("cards.json"));
        QVERIFY(store.load().isEmpty());
        MainWindow window(store);
        window.show();
        auto *panels = window.findChild<QSplitter *>("views");
        auto *samples = window.findChild<QPushButton *>("samples");
        auto *add = window.findChild<QPushButton *>("add");
        auto *remove = window.findChild<QPushButton *>("remove");
        auto *word = window.findChild<QLineEdit *>("newWord");
        auto *translation = window.findChild<QLineEdit *>("newTranslation");
        auto *example = window.findChild<QLineEdit *>("newExample");
        auto *addError = window.findChild<QLabel *>("addError");
        auto *search = window.findChild<QLineEdit *>("search");
        auto *table = window.findChild<QTableWidget *>("cards");
        auto *start = window.findChild<QPushButton *>("start");
        auto *finish = window.findChild<QPushButton *>("finish");
        QVERIFY(panels && samples && add && search && table && start && finish);
        QVERIFY(remove && word && translation && example && addError);
        QCOMPARE(panels->count(), 2);
        QVERIFY(panels->widget(0)->isAncestorOf(table));
        QVERIFY(panels->widget(1)->isAncestorOf(start));
        QTest::mouseClick(samples, Qt::LeftButton);
        QCOMPARE(table->rowCount(), 5);
        search->setText(QStringLiteral("ГАВАНЬ"));
        QCOMPARE(table->rowCount(), 1);
        QCOMPARE(table->item(0, 0)->text(), QStringLiteral("harbour"));
        search->clear();

        word->setText("bonjour");
        QTest::mouseClick(add, Qt::LeftButton);
        QVERIFY(!QApplication::activeModalWidget());
        QVERIFY(addError->isVisible());
        QVERIFY(!addError->text().isEmpty());
        QCOMPARE(word->text(), QStringLiteral("bonjour"));
        QCOMPARE(store.cards().size(), 5);
        translation->setText(QStringLiteral("здравствуйте"));
        example->setText("Bonjour, Marie !");
        QTest::mouseClick(add, Qt::LeftButton);
        QVERIFY(!QApplication::activeModalWidget());
        QVERIFY(!addError->isVisible());
        QVERIFY(word->text().isEmpty() && translation->text().isEmpty() && example->text().isEmpty());
        QCOMPARE(store.cards().size(), 6);
        QCOMPARE(table->rowCount(), 6);
        const auto addedId = store.cards().constLast().id;
        QCOMPARE(store.cards().constLast().text.example, QStringLiteral("Bonjour, Marie !"));
        search->setText(QStringLiteral("bonjour"));
        QCOMPARE(table->rowCount(), 1);
        table->selectRow(0);
        QVERIFY(remove->isEnabled());
        QTest::mouseClick(remove, Qt::LeftButton);
        QVERIFY(!QApplication::activeModalWidget());
        QVERIFY(!store.find(addedId));
        QCOMPARE(table->rowCount(), 0);
        search->clear();
        QCOMPARE(table->rowCount(), 5);
        QTest::mouseClick(start, Qt::LeftButton);
        QVERIFY(table->isColumnHidden(1));
        QTest::mouseClick(finish, Qt::LeftButton);
        QVERIFY(!table->isColumnHidden(1));
        QCOMPARE(store.cards().constFirst().box, 1);
    }

};

QTEST_MAIN(MainWindowTest)
#include "test_mainwindow.moc"
