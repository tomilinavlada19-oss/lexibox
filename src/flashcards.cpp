#include "flashcards.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QSet>

#include <algorithm>
#include <array>
#include <utility>

namespace {
CardText clean(CardText text)
{
    return {text.word.trimmed(), text.translation.trimmed(), text.example.trimmed()};
}

bool valid(const CardText &text)
{
    return !text.word.isEmpty() && text.word.size() <= 120
        && !text.translation.isEmpty() && text.translation.size() <= 180
        && text.example.size() <= 400;
}

const QString invalidText = QStringLiteral(
    "Укажите слово (до 120 символов) и перевод (до 180). Пример — до 400 символов.");
const QString missingCard = QStringLiteral("Карточка не найдена.");
const QString invalidDate = QStringLiteral("Некорректная дата.");

Flashcard newCard(CardText text, QDate today)
{
    return {QUuid::createUuid(), std::move(text), 1, today};
}
}

int Leitner::interval(int box)
{
    constexpr std::array<int, boxCount> days{1, 2, 4, 8, 16};
    Q_ASSERT(box >= 1 && box <= boxCount);
    return days.at(static_cast<std::size_t>(box - 1));
}

Flashcard Leitner::review(Flashcard card, Grade grade, QDate today)
{
    card.box = grade == Grade::Again ? 1 : std::min(card.box + 1, boxCount);
    card.due = today.addDays(interval(card.box));
    return card;
}

QList<QUuid> Leitner::dueCards(const QList<Flashcard> &cards, QDate today)
{
    QList<const Flashcard *> due;
    for (const auto &card : cards) {
        if (card.due <= today)
            due.append(&card);
    }
    std::stable_sort(due.begin(), due.end(), [](const auto *left, const auto *right) {
        if (left->due != right->due)
            return left->due < right->due;
        return left->box < right->box;
    });

    QList<QUuid> ids;
    ids.reserve(due.size());
    for (const auto *card : std::as_const(due))
        ids.append(card->id);
    return ids;
}

CardStore::CardStore(QString path) : path_(std::move(path)) {}

QString CardStore::load()
{
    cards_.clear();
    writable_ = false;
    if (!QFileInfo::exists(path_)) {
        writable_ = true;
        return {};
    }

    QFile file(path_);
    if (!file.open(QIODevice::ReadOnly))
        return QStringLiteral("Не удалось открыть хранилище. %1").arg(file.errorString());
    const auto bytes = file.readAll();
    if (file.error() != QFileDevice::NoError)
        return QStringLiteral("Не удалось прочитать хранилище. %1").arg(file.errorString());
    const auto document = QJsonDocument::fromJson(bytes);
    const auto root = document.object();
    if (root.value("version").toDouble() != 1 || !root.value("cards").isArray())
        return QStringLiteral("Неверный формат или версия файла карточек.");

    QList<Flashcard> loaded;
    QSet<QUuid> ids;
    const auto records = root.value("cards").toArray();
    for (const auto &record : records) {
        const auto row = record.toObject();
        const QUuid id(row.value("id").toString());
        const auto box = row.value("box").toInt();
        const auto due = QDate::fromString(row.value("due").toString(), Qt::ISODate);
        const auto example = row.value("example");
        auto text = clean({row.value("word").toString(), row.value("translation").toString(),
                           example.toString()});
        if (id.isNull() || ids.contains(id) || !valid(text) || box < 1
            || box > Leitner::boxCount || !due.isValid()
            || (!example.isUndefined() && !example.isString())) {
            return QStringLiteral("Ошибка в карточке № %1.").arg(loaded.size() + 1);
        }
        ids.insert(id);
        loaded.append({id, std::move(text), box, due});
    }
    cards_ = std::move(loaded);
    writable_ = true;
    return {};
}

QString CardStore::commit(QList<Flashcard> candidate)
{
    if (!writable_)
        return QStringLiteral("Хранилище недоступно для записи.");

    QJsonArray rows;
    for (const auto &card : std::as_const(candidate)) {
        rows.append(QJsonObject{
            {"id", card.id.toString(QUuid::WithoutBraces)}, {"word", card.text.word},
            {"translation", card.text.translation}, {"example", card.text.example},
            {"box", card.box}, {"due", card.due.toString(Qt::ISODate)}
        });
    }
    const auto bytes = QJsonDocument(QJsonObject{{"version", 1}, {"cards", rows}}).toJson();

    if (!QDir().mkpath(QFileInfo(path_).absolutePath()))
        return QStringLiteral("Не удалось создать каталог данных.");
    QSaveFile file(path_);
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit())
        return QStringLiteral("Не удалось сохранить карточки. %1").arg(file.errorString());

    cards_ = std::move(candidate);
    return {};
}

qsizetype CardStore::indexOf(const QUuid &id) const
{
    const auto found = std::find_if(cards_.cbegin(), cards_.cend(), [&](const auto &card) {
        return card.id == id;
    });
    return found == cards_.cend() ? -1 : found - cards_.cbegin();
}

const Flashcard *CardStore::find(const QUuid &id) const
{
    const auto index = indexOf(id);
    return index < 0 ? nullptr : &cards_.at(index);
}

QString CardStore::add(CardText text, QDate today)
{
    text = clean(std::move(text));
    if (!valid(text))
        return invalidText;
    if (!today.isValid())
        return invalidDate;
    auto candidate = cards_;
    candidate.append(newCard(std::move(text), today));
    return commit(std::move(candidate));
}

QString CardStore::edit(const QUuid &id, CardText text, QDate today)
{
    text = clean(std::move(text));
    if (!valid(text))
        return invalidText;
    const auto index = indexOf(id);
    if (index < 0)
        return missingCard;
    if (!today.isValid())
        return invalidDate;
    auto candidate = cards_;
    auto &card = candidate[index];
    if (text.word != card.text.word || text.translation != card.text.translation) {
        card.box = 1;
        card.due = today;
    }
    card.text = std::move(text);
    return commit(std::move(candidate));
}

QString CardStore::remove(const QUuid &id)
{
    const auto index = indexOf(id);
    if (index < 0)
        return missingCard;
    auto candidate = cards_;
    candidate.removeAt(index);
    return commit(std::move(candidate));
}

QString CardStore::review(const QUuid &id, Grade grade, QDate today)
{
    const auto index = indexOf(id);
    if (index < 0)
        return missingCard;
    if (!today.isValid())
        return invalidDate;
    if (cards_.at(index).due > today)
        return QStringLiteral("Дата повторения ещё не наступила.");
    auto candidate = cards_;
    candidate[index] = Leitner::review(cards_.at(index), grade, today);
    return commit(std::move(candidate));
}

QString CardStore::addExamples(QDate today)
{
    if (!today.isValid())
        return invalidDate;
    const QList<CardText> examples{
        {QStringLiteral("harbour"), QStringLiteral("гавань"), QStringLiteral("The boat entered the harbour.")},
        {QStringLiteral("spark"), QStringLiteral("искра"), QStringLiteral("A spark lit the fire.")},
        {QStringLiteral("kind"), QStringLiteral("добрый"), QStringLiteral("That was a kind gesture.")},
        {QStringLiteral("wander"), QStringLiteral("бродить"), QStringLiteral("We wandered through the old town.")},
        {QStringLiteral("shelter"), QStringLiteral("укрытие"), QStringLiteral("They found shelter from the rain.")}
    };
    auto candidate = cards_;
    for (const auto &example : examples) {
        const auto exists = std::any_of(candidate.cbegin(), candidate.cend(), [&](const auto &card) {
            return card.text.word.compare(example.word, Qt::CaseInsensitive) == 0
                && card.text.translation.compare(example.translation, Qt::CaseInsensitive) == 0;
        });
        if (!exists)
            candidate.append(newCard(example, today));
    }
    return commit(std::move(candidate));
}
