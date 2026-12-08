#pragma once

#include <QDate>
#include <QList>
#include <QString>
#include <QUuid>

struct CardText {
    QString word;
    QString translation;
    QString example;
};

struct Flashcard {
    QUuid id;
    CardText text;
    int box;
    QDate due;
};

enum class Grade { Again, Remembered };

class Leitner final {
public:
    static constexpr int boxCount = 5;
    static int interval(int box);
    static Flashcard review(Flashcard card, Grade grade, QDate today);
    static QList<QUuid> dueCards(const QList<Flashcard> &cards, QDate today);
};

class CardStore final {
public:
    explicit CardStore(QString path);

    QString load();
    const QList<Flashcard> &cards() const { return cards_; }
    const Flashcard *find(const QUuid &id) const;
    bool writable() const { return writable_; }
    const QString &path() const { return path_; }

    QString add(CardText text, QDate today);
    QString edit(const QUuid &id, CardText text, QDate today);
    QString remove(const QUuid &id);
    QString review(const QUuid &id, Grade grade, QDate today);
    QString addExamples(QDate today);

private:
    QString commit(QList<Flashcard> candidate);
    qsizetype indexOf(const QUuid &id) const;

    QString path_;
    QList<Flashcard> cards_;
    bool writable_ = false;
};
