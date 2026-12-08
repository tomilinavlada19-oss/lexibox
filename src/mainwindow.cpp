#include "mainwindow.h"

#include <QAbstractItemView>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFont>
#include <QFormLayout>
#include <QFrame>
#include <QGridLayout>
#include <QGroupBox>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMessageBox>
#include <QProgressBar>
#include <QPushButton>
#include <QScrollArea>
#include <QStatusBar>
#include <QSplitter>
#include <QTableWidget>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>

namespace {
QLabel *label(const QString &text, const QString &name = {})
{
    auto *result = new QLabel(text);
    result->setObjectName(name);
    result->setTextFormat(Qt::PlainText);
    return result;
}

QPushButton *button(const QString &text, const QString &name)
{
    auto *result = new QPushButton(text);
    result->setObjectName(name);
    return result;
}
}

MainWindow::MainWindow(CardStore &store) : store_(store)
{
    setWindowTitle("LexiBox");
    setMinimumSize(760, 440);
    resize(940, 540);

    auto *body = new QWidget;
    auto *layout = new QVBoxLayout(body);

    auto *stats = new QHBoxLayout;
    dueStat_ = label({}, "dueStat");
    totalStat_ = label({}, "totalStat");
    masteredStat_ = label({}, "masteredStat");
    const QList<QPair<QString, QLabel *>> metrics{
        {QStringLiteral("К повторению"), dueStat_},
        {QStringLiteral("Всего карточек"), totalStat_},
        {QStringLiteral("В пятой коробке"), masteredStat_}
    };
    for (const auto &metric : metrics) {
        stats->addWidget(label(metric.first + QStringLiteral(":")));
        stats->addWidget(metric.second);
        stats->addSpacing(12);
    }
    stats->addStretch();
    layout->addLayout(stats);

    auto *panels = new QSplitter(Qt::Horizontal);
    panels->setObjectName("views");
    panels->setChildrenCollapsible(false);
    panels->addWidget(buildLibraryPage());
    panels->addWidget(buildReviewPage());
    panels->setSizes({540, 380});
    panels->setStretchFactor(0, 3);
    panels->setStretchFactor(1, 2);
    layout->addWidget(panels, 1);
    setCentralWidget(body);
    statusBar()->showMessage(store_.writable()
        ? QStringLiteral("Интервалы по коробкам · 1, 2, 4, 8 и 16 дней")
        : QStringLiteral("Хранилище недоступно для записи"));
    refresh();
    auto *clock = new QTimer(this);
    connect(clock, &QTimer::timeout, this, [this] {
        if (shownDate_ != QDate::currentDate())
            refresh();
    });
    clock->start(1000);
}

QWidget *MainWindow::buildReviewPage()
{
    auto *page = new QGroupBox(QStringLiteral("Повторение"));
    auto *layout = new QVBoxLayout(page);
    reviewStatus_ = label({}, "reviewStatus");
    layout->addWidget(reviewStatus_);
    progress_ = new QProgressBar;
    progress_->setTextVisible(false);
    progress_->setAccessibleName(QStringLiteral("Ход занятия"));
    layout->addWidget(progress_);

    auto *card = new QGroupBox(QStringLiteral("Карточка"));
    auto *cardLayout = new QVBoxLayout(card);
    auto *scroll = new QScrollArea;
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidgetResizable(true);
    auto *content = new QWidget;
    auto *inside = new QVBoxLayout(content);
    inside->addStretch();
    prompt_ = label({}, "prompt");
    answer_ = label({}, "answer");
    example_ = label({}, "example");
    auto promptFont = prompt_->font();
    promptFont.setPointSize(16);
    promptFont.setBold(true);
    prompt_->setFont(promptFont);
    for (auto *part : {prompt_, answer_, example_}) {
        part->setWordWrap(true);
        part->setAlignment(Qt::AlignCenter);
        inside->addWidget(part);
    }
    inside->addStretch();
    scroll->setWidget(content);
    cardLayout->addWidget(scroll);
    layout->addWidget(card, 1);

    auto *actions = new QHBoxLayout;
    actions->addStretch();
    start_ = button(QStringLiteral("Начать повторение"), "start");
    reveal_ = button(QStringLiteral("Показать перевод"), "reveal");
    again_ = button(QStringLiteral("Не помню"), "again");
    remember_ = button(QStringLiteral("Помню"), "remember");
    finish_ = button(QStringLiteral("Завершить занятие"), "finish");
    for (auto *action : {start_, reveal_, again_, remember_})
        actions->addWidget(action);
    actions->addStretch();
    layout->addLayout(actions);
    layout->addWidget(finish_, 0, Qt::AlignHCenter);
    connect(start_, &QPushButton::clicked, this, &MainWindow::startReview);
    connect(finish_, &QPushButton::clicked, this, &MainWindow::finishReview);
    connect(reveal_, &QPushButton::clicked, this, &MainWindow::reveal);
    connect(again_, &QPushButton::clicked, this, [this] { grade(Grade::Again); });
    connect(remember_, &QPushButton::clicked, this, [this] { grade(Grade::Remembered); });
    return page;
}

QWidget *MainWindow::buildLibraryPage()
{
    auto *page = new QGroupBox(QStringLiteral("Словарь"));
    auto *layout = new QVBoxLayout(page);
    auto *searchLayout = new QHBoxLayout;
    search_ = new QLineEdit;
    search_->setObjectName("search");
    search_->setPlaceholderText(QStringLiteral("Введите текст"));
    search_->setClearButtonEnabled(true);
    auto *searchLabel = label(QStringLiteral("Поиск"));
    searchLabel->setBuddy(search_);
    searchLayout->addWidget(searchLabel);
    searchLayout->addWidget(search_);
    layout->addLayout(searchLayout);
    translationHint_ = label(QStringLiteral("Переводы скрыты до конца занятия"));
    translationHint_->setWordWrap(true);
    layout->addWidget(translationHint_);

    libraryActions_ = new QGroupBox(QStringLiteral("Действия с карточками"));
    auto *actions = new QGridLayout(libraryActions_);
    auto *form = new QFormLayout;
    auto *word = new QLineEdit;
    auto *translation = new QLineEdit;
    auto *example = new QLineEdit;
    word->setObjectName("newWord");
    translation->setObjectName("newTranslation");
    example->setObjectName("newExample");
    word->setMaxLength(120);
    translation->setMaxLength(180);
    example->setMaxLength(400);
    example->setPlaceholderText(QStringLiteral("Необязательно"));
    form->addRow(QStringLiteral("Слово"), word);
    form->addRow(QStringLiteral("Перевод"), translation);
    form->addRow(QStringLiteral("Пример"), example);
    actions->addLayout(form, 0, 0, 1, 2);
    auto *addError = label({}, "addError");
    addError->setWordWrap(true);
    addError->hide();
    actions->addWidget(addError, 1, 0, 1, 2);

    auto *samples = button(QStringLiteral("Загрузить примеры"), "samples");
    auto *add = button(QStringLiteral("Добавить карточку"), "add");
    edit_ = button(QStringLiteral("Редактировать"), "edit");
    remove_ = button(QStringLiteral("Удалить"), "remove");
    actions->addWidget(add, 2, 0);
    actions->addWidget(edit_, 2, 1);
    actions->addWidget(samples, 3, 0);
    actions->addWidget(remove_, 3, 1);

    table_ = new QTableWidget(0, 4);
    table_->setObjectName("cards");
    table_->setAccessibleName(QStringLiteral("Словарь"));
    table_->setHorizontalHeaderLabels({QStringLiteral("Слово"), QStringLiteral("Перевод"),
                                       QStringLiteral("Коробка"), QStringLiteral("Следующая дата")});
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->setSelectionMode(QAbstractItemView::SingleSelection);
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table_->setAlternatingRowColors(true);
    table_->verticalHeader()->hide();
    table_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table_->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    table_->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    layout->addWidget(table_, 1);
    layout->addWidget(libraryActions_);
    add->setEnabled(store_.writable());
    samples->setEnabled(store_.writable());
    connect(search_, &QLineEdit::textChanged, this, &MainWindow::refreshLibrary);
    connect(add, &QPushButton::clicked, this, [this, word, translation, example, addError] {
        const CardText entered{word->text(), translation->text(), example->text()};
        const auto error = store_.add(entered, QDate::currentDate());
        addError->setText(error);
        addError->setVisible(!error.isEmpty());
        if (!error.isEmpty())
            return;
        word->clear();
        translation->clear();
        example->clear();
        word->setFocus();
        refresh();
        statusBar()->showMessage(QStringLiteral("Карточка добавлена"), 4000);
    });
    connect(edit_, &QPushButton::clicked, this, &MainWindow::editCard);
    connect(table_, &QTableWidget::cellDoubleClicked, this, [this] {
        if (libraryActions_->isEnabled())
            editCard();
    });
    connect(remove_, &QPushButton::clicked, this, &MainWindow::removeCard);
    connect(samples, &QPushButton::clicked, this, [this] {
        if (!showError(store_.addExamples(QDate::currentDate()))) {
            refresh();
            statusBar()->showMessage(QStringLiteral("Примеры загружены"), 4000);
        }
    });
    connect(table_, &QTableWidget::itemSelectionChanged, this, [this] {
        const bool available = store_.writable() && !selectedCard().isNull();
        edit_->setEnabled(available);
        remove_->setEnabled(available);
    });
    return page;
}

void MainWindow::refresh()
{
    shownDate_ = QDate::currentDate();
    const auto &cards = store_.cards();
    const auto due = std::count_if(cards.cbegin(), cards.cend(), [this](const auto &card) {
        return card.due <= shownDate_;
    });
    const auto mastered = std::count_if(cards.cbegin(), cards.cend(), [](const auto &card) {
        return card.box == Leitner::boxCount;
    });
    dueStat_->setNum(static_cast<int>(due));
    totalStat_->setNum(static_cast<int>(cards.size()));
    masteredStat_->setNum(static_cast<int>(mastered));
    renderReview();
    refreshLibrary();
}

QUuid MainWindow::selectedCard() const
{
    const auto *item = table_->item(table_->currentRow(), 0);
    return item && item->isSelected() ? item->data(Qt::UserRole).toUuid() : QUuid{};
}

void MainWindow::refreshLibrary()
{
    const auto selected = selectedCard();
    const auto query = search_->text().trimmed();
    const bool hideTranslations = position_ < queue_.size();
    libraryActions_->setEnabled(!hideTranslations && store_.writable());
    translationHint_->setVisible(hideTranslations);
    search_->setAccessibleName(hideTranslations
        ? QStringLiteral("Поиск по слову")
        : QStringLiteral("Поиск по слову, переводу или примеру"));
    table_->setColumnHidden(1, hideTranslations);
    table_->setRowCount(0);
    for (const auto &card : store_.cards()) {
        const auto &text = card.text;
        if (!text.word.contains(query, Qt::CaseInsensitive)
            && (hideTranslations || (!text.translation.contains(query, Qt::CaseInsensitive)
                && !text.example.contains(query, Qt::CaseInsensitive))))
            continue;
        const int row = table_->rowCount();
        table_->insertRow(row);
        auto *word = new QTableWidgetItem(text.word);
        word->setData(Qt::UserRole, card.id);
        word->setToolTip(text.word);
        table_->setItem(row, 0, word);
        if (!hideTranslations) {
            auto *translation = new QTableWidgetItem(text.translation);
            translation->setToolTip(text.translation);
            table_->setItem(row, 1, translation);
        }
        table_->setItem(row, 2, new QTableWidgetItem(QString::number(card.box)));
        table_->setItem(row, 3, new QTableWidgetItem(QLocale().toString(card.due, QLocale::ShortFormat)));
        if (card.id == selected)
            table_->selectRow(row);
    }
    const bool available = store_.writable() && !selectedCard().isNull();
    edit_->setEnabled(available);
    remove_->setEnabled(available);
}

void MainWindow::renderReview()
{
    while (position_ < queue_.size() && !store_.find(queue_.at(position_))) {
        queue_.removeAt(position_);
        revealed_ = false;
    }
    const auto *card = position_ < queue_.size() ? store_.find(queue_.at(position_)) : nullptr;
    const bool active = card != nullptr;
    const auto &cards = store_.cards();
    const bool due = std::any_of(cards.cbegin(), cards.cend(), [this](const auto &entry) {
        return entry.due <= shownDate_;
    });
    progress_->setVisible(!queue_.isEmpty());
    progress_->setRange(0, static_cast<int>(queue_.size()));
    progress_->setValue(static_cast<int>(position_));
    start_->setVisible(!active && due && store_.writable());
    finish_->setVisible(active);
    reveal_->setVisible(active && !revealed_);
    again_->setVisible(active && revealed_);
    remember_->setVisible(active && revealed_);
    answer_->setVisible(active && revealed_);
    example_->setVisible(active && revealed_ && !card->text.example.isEmpty());
    if (active) {
        reviewStatus_->setText(QStringLiteral("Карточка %1 из %2  ·  Коробка %3")
                               .arg(position_ + 1).arg(queue_.size()).arg(card->box));
        prompt_->setText(card->text.word);
        answer_->setText(revealed_ ? card->text.translation : QString{});
        example_->setText(revealed_ ? card->text.example : QString{});
        return;
    }
    answer_->clear();
    example_->clear();
    reviewStatus_->setText(sessionStarted_ ? QStringLiteral("Итоги занятия") : QStringLiteral("Повторение слов"));
    if (sessionStarted_) {
        prompt_->setText(QStringLiteral("Занятие завершено\nВспомнили %1 из %2")
                         .arg(remembered_).arg(position_));
    } else if (due) {
        prompt_->setText(QStringLiteral("Есть карточки к повторению"));
    } else if (cards.isEmpty()) {
        prompt_->setText(QStringLiteral("Добавьте карточки в словарь"));
    } else {
        const auto next = std::min_element(cards.cbegin(), cards.cend(), [](const auto &a, const auto &b) {
            return a.due < b.due;
        });
        prompt_->setText(QStringLiteral("На сегодня всё\nСледующее повторение %1")
                         .arg(QLocale().toString(next->due, QLocale::ShortFormat)));
    }
}

void MainWindow::startReview()
{
    queue_ = Leitner::dueCards(store_.cards(), QDate::currentDate());
    position_ = 0;
    remembered_ = 0;
    revealed_ = false;
    sessionStarted_ = !queue_.isEmpty();
    refresh();
}

void MainWindow::finishReview()
{
    queue_.resize(position_);
    revealed_ = false;
    refresh();
}

void MainWindow::reveal()
{
    revealed_ = true;
    renderReview();
}

void MainWindow::grade(Grade value)
{
    if (position_ >= queue_.size() || !revealed_)
        return;
    if (showError(store_.review(queue_.at(position_), value, QDate::currentDate())))
        return;
    ++position_;
    if (value == Grade::Remembered)
        ++remembered_;
    revealed_ = false;
    refresh();
}

void MainWindow::editCard()
{
    const auto id = selectedCard();
    const auto *card = store_.find(id);
    if (!card)
        return;
    const auto &existing = card->text;

    QDialog dialog(this);
    dialog.setWindowTitle(QStringLiteral("Редактирование карточки"));
    dialog.setMinimumWidth(555);
    auto *form = new QFormLayout(&dialog);
    auto *word = new QLineEdit(existing.word);
    auto *translation = new QLineEdit(existing.translation);
    auto *example = new QLineEdit(existing.example);
    word->setMaxLength(120);
    translation->setMaxLength(180);
    example->setMaxLength(400);
    form->addRow(QStringLiteral("Слово"), word);
    form->addRow(QStringLiteral("Перевод"), translation);
    form->addRow(QStringLiteral("Пример (необязательно)"), example);
    auto *hint = label(QStringLiteral("При изменении слова или перевода карточка вернётся в первую коробку."));
    hint->setWordWrap(true);
    form->addRow(hint);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel);
    buttons->button(QDialogButtonBox::Save)->setText(QStringLiteral("Сохранить"));
    buttons->button(QDialogButtonBox::Cancel)->setText(QStringLiteral("Отмена"));
    form->addRow(buttons);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
        const CardText entered{word->text(), translation->text(), example->text()};
        const auto error = store_.edit(id, entered, QDate::currentDate());
        if (error.isEmpty())
            dialog.accept();
        else
            QMessageBox::warning(&dialog, "LexiBox", error);
    });
    if (dialog.exec() == QDialog::Accepted)
        refresh();
}

void MainWindow::removeCard()
{
    const auto id = selectedCard();
    if (id.isNull() || showError(store_.remove(id)))
        return;
    refresh();
    statusBar()->showMessage(QStringLiteral("Карточка удалена"), 4000);
}

bool MainWindow::showError(const QString &error)
{
    if (error.isEmpty())
        return false;
    QMessageBox::warning(this, "LexiBox", error);
    return true;
}
