#include "flashcards.h"

#include <QDir>
#include <QFile>
#include "test_directory.h"
#include <QtTest>

namespace {
const QDate today(2026, 12, 8);

CardText example()
{
    return {QStringLiteral("  maison "), QStringLiteral(" дом "),
            QStringLiteral(" C’est une maison. ")};
}

QByteArray readFile(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return file.readAll();
}
}

class FlashcardsTest : public QObject {
    Q_OBJECT

private slots:
    void transitions_data()
    {
        QTest::addColumn<int>("from");
        QTest::addColumn<bool>("remembered");
        QTest::addColumn<int>("to");
        QTest::addColumn<int>("days");
        QTest::newRow("1-to-2") << 1 << true << 2 << 2;
        QTest::newRow("2-to-3") << 2 << true << 3 << 4;
        QTest::newRow("3-to-4") << 3 << true << 4 << 8;
        QTest::newRow("4-to-5") << 4 << true << 5 << 16;
        QTest::newRow("5-to-5") << 5 << true << 5 << 16;
        for (int box = 1; box <= 5; ++box) {
            const auto name = QByteArray("forgot-box-") + QByteArray::number(box);
            QTest::newRow(name.constData()) << box << false << 1 << 1;
        }
    }

    void transitions()
    {
        QFETCH(int, from);
        QFETCH(bool, remembered);
        QFETCH(int, to);
        QFETCH(int, days);
        const Flashcard card{QUuid::createUuid(), example(), from, today.addDays(-3)};
        const auto result = Leitner::review(card, remembered ? Grade::Remembered : Grade::Again, today);
        QCOMPARE(result.box, to);
        QCOMPARE(result.due, today.addDays(days));
        QCOMPARE(result.id, card.id);
        QCOMPARE(result.text.word, card.text.word);
    }

    void dueCardsFilterAndOrder()
    {
        const Flashcard future{QUuid::createUuid(), example(), 1, today.addDays(1)};
        const Flashcard exact{QUuid::createUuid(), example(), 1, today};
        const Flashcard old5{QUuid::createUuid(), example(), 5, today.addDays(-1)};
        const Flashcard old1{QUuid::createUuid(), example(), 1, today.addDays(-1)};
        const Flashcard tied{QUuid::createUuid(), example(), 1, today.addDays(-1)};
        const QList<QUuid> expected{old1.id, tied.id, old5.id, exact.id};
        QCOMPARE(Leitner::dueCards({exact, old5, future, old1, tied}, today), expected);
        QVERIFY(Leitner::dueCards({future}, today).isEmpty());
    }

    void persistenceAndRemoval()
    {
        TestDirectory directory;
        QVERIFY(directory.isValid());
        const auto path = directory.filePath("data/cards.json");
        CardStore store(path);
        QVERIFY(store.load().isEmpty());
        QVERIFY(store.add(example(), today).isEmpty());
        QCOMPARE(store.cards().size(), 1);
        const auto id = store.cards().first().id;
        QCOMPARE(store.find(id)->due, today);
        QVERIFY(store.review(id, Grade::Remembered, today).isEmpty());
        QVERIFY(!store.review(id, Grade::Remembered, today).isEmpty());

        CardStore reopened(path);
        QVERIFY(reopened.load().isEmpty());
        const auto *card = reopened.find(id);
        QVERIFY(card);
        QCOMPARE(card->text.word, QStringLiteral("maison"));
        QCOMPARE(card->text.translation, QStringLiteral("дом"));
        QCOMPARE(card->text.example, QStringLiteral("C’est une maison."));
        QCOMPARE(card->box, 2);
        QCOMPARE(card->due, today.addDays(2));
        QVERIFY(reopened.remove(id).isEmpty());
        QVERIFY(store.load().isEmpty());
        QVERIFY(store.cards().isEmpty());
    }

    void editResetsOnlyLearningText()
    {
        TestDirectory directory;
        QVERIFY(directory.isValid());
        CardStore store(directory.filePath("cards.json"));
        QVERIFY(store.load().isEmpty());
        QVERIFY(store.add(example(), today).isEmpty());
        const auto id = store.cards().first().id;
        QVERIFY(store.review(id, Grade::Remembered, today).isEmpty());
        auto text = store.find(id)->text;
        text.example = QStringLiteral("Un autre exemple.");
        QVERIFY(store.edit(id, text, today.addDays(1)).isEmpty());
        QCOMPARE(store.find(id)->box, 2);
        QCOMPARE(store.find(id)->due, today.addDays(2));
        text.translation = QStringLiteral("жилище");
        QVERIFY(store.edit(id, text, today.addDays(1)).isEmpty());
        QCOMPARE(store.find(id)->box, 1);
        QCOMPARE(store.find(id)->due, today.addDays(1));
    }

    void validation()
    {
        TestDirectory directory;
        QVERIFY(directory.isValid());
        CardStore store(directory.filePath("cards.json"));
        QVERIFY(store.load().isEmpty());
        QVERIFY(!store.add({"  ", "word", {}}, today).isEmpty());
        QVERIFY(!store.add({"word", {}, {}}, today).isEmpty());
        QVERIFY(!store.add({"word", QString(181, 'a'), {}}, today).isEmpty());
        QVERIFY(!store.add(example(), {}).isEmpty());
        QVERIFY(!store.remove(QUuid::createUuid()).isEmpty());
        QVERIFY(store.cards().isEmpty());
        QVERIFY(!QFile::exists(store.path()));
    }

    void malformedStoreIsPreserved()
    {
        TestDirectory directory;
        QVERIFY(directory.isValid());
        const auto path = directory.filePath("cards.json");
        const QByteArray invalid = R"({"version":1,"cards":[{"word":"incomplete"}]})";
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        QCOMPARE(file.write(invalid), invalid.size());
        file.close();
        CardStore store(path);
        QVERIFY(!store.load().isEmpty());
        QVERIFY(!store.writable());
        QVERIFY(!store.add(example(), today).isEmpty());
        QCOMPARE(readFile(path), invalid);
    }

    void failedSaveDoesNotUpdateMemory()
    {
        TestDirectory directory;
        QVERIFY(directory.isValid());
        QDir root(directory.path());
        QVERIFY(root.mkdir("data"));
        const auto path = directory.filePath("data/cards.json");
        CardStore store(path);
        QVERIFY(store.load().isEmpty());
        QVERIFY(store.add(example(), today).isEmpty());
        const auto id = store.cards().first().id;
        QVERIFY(root.rename("data", "backup"));
        QFile blocker(directory.filePath("data"));
        QVERIFY(blocker.open(QIODevice::WriteOnly));
        blocker.close();
        QVERIFY(!store.review(id, Grade::Remembered, today).isEmpty());
        QCOMPARE(store.find(id)->box, 1);
        QCOMPARE(store.find(id)->due, today);
        QVERIFY(!readFile(directory.filePath("backup/cards.json")).isEmpty());
        QVERIFY(blocker.remove());
        QVERIFY(root.rename("backup", "data"));
        QVERIFY(store.review(id, Grade::Remembered, today).isEmpty());
        QCOMPARE(store.find(id)->box, 2);
    }

    void samplesDoNotDuplicate()
    {
        TestDirectory directory;
        QVERIFY(directory.isValid());
        CardStore store(directory.filePath("cards.json"));
        QVERIFY(store.load().isEmpty());
        QVERIFY(store.addExamples(today).isEmpty());
        QCOMPARE(store.cards().size(), 5);
        const auto id = store.cards().first().id;
        QVERIFY(store.review(id, Grade::Remembered, today).isEmpty());
        QVERIFY(store.addExamples(today.addDays(1)).isEmpty());
        QCOMPARE(store.cards().size(), 5);
        QCOMPARE(store.find(id)->box, 2);
    }
};

QTEST_APPLESS_MAIN(FlashcardsTest)
#include "test_flashcards.moc"
