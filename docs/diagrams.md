# Схемы проекта

## UML-диаграмма классов

```mermaid
classDiagram
    QMainWindow <|-- MainWindow
    MainWindow --> CardStore : вызывает операции
    MainWindow ..> Leitner : формирует очередь
    CardStore ..> Leitner : пересчитывает расписание
    CardStore "1" *-- "0..*" Flashcard : хранит
    Flashcard "1" *-- "1" CardText : содержит
    Leitner ..> Grade
    Leitner ..> Flashcard
    class MainWindow {
        -queue_ QList~QUuid~
        -position_ qsizetype
        -revealed_ bool
        -startReview()
        -reveal()
        -grade(value)
    }
    class CardStore {
        -path_ QString
        -writable_ bool
        +load() QString
        +add(text, today) QString
        +edit(id, text, today) QString
        +remove(id) QString
        +review(id, grade, today) QString
        -commit(candidate) QString
    }
    class Flashcard {
        +id QUuid
        +box int
        +due QDate
    }
    class CardText {
        +word QString
        +translation QString
        +example QString
    }
    class Leitner {
        +interval(box)$ int
        +review(card, grade, today)$ Flashcard
        +dueCards(cards, today)$ QList~QUuid~
    }
    class Grade {
        <<enumeration>>
        Again
        Remembered
    }
```

## Подготовка и проведение занятия

```mermaid
flowchart TD
    A([Начать повторение]) --> B[Отобрать карточки с датой ≤ сегодня]
    B --> C[Упорядочить по дате и коробке]
    C --> D{Есть следующая карточка?}
    D -- Нет --> E([Показать итоги или сообщение])
    D -- Да --> F[Показать слово]
    F --> G[По запросу открыть перевод и пример]
    G --> H[Получить оценку и вычислить расписание]
    H --> I{Изменение сохранено?}
    I -- Нет --> J[Сообщить об ошибке]
    J --> G
    I -- Да --> K[Обновить счётчики и перейти дальше]
    K --> D
```

## Расчёт следующей даты

```mermaid
flowchart TD
    A([Получена оценка]) --> B{Помню?}
    B -- Да --> C["Коробка ← min(текущая + 1, 5)"]
    B -- Нет --> D["Коробка ← 1"]
    C --> E[Взять интервал итоговой коробки]
    D --> E
    E --> F["Дата ← сегодня + интервал"]
    F --> G([Вернуть обновлённую карточку])
```
