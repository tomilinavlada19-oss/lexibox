#include "mainwindow.h"

#include <QAbstractItemView>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFont>
#include <QFormLayout>
#include <QFrame>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMessageBox>
#include <QProgressBar>
#include <QPushButton>
#include <QScrollArea>
#include <QStatusBar>
#include <QTabWidget>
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

QPushButton *button(const QString &text, const QString &name, const QString &role = {})
{
    auto *result = new QPushButton(text);
    result->setObjectName(name);
    result->setProperty("role", role);
    return result;
}
}

MainWindow::MainWindow(CardStore &store) : store_(store)
{
    setWindowTitle("LexiBox");
    setMinimumSize(780, 600);
    resize(1024, 720);
    QFont uiFont = font();
    uiFont.setPointSize(11);
    setFont(uiFont);

    auto *body = new QWidget;
    auto *layout = new QVBoxLayout(body);
    layout->setContentsMargins(30, 20, 30, 8);
    layout->setSpacing(16);
    auto *title = label("LexiBox", "brand");
    layout->addWidget(title);

    auto *stats = new QHBoxLayout;
    stats->setSpacing(12);
    dueStat_ = label({}, "dueStat");
    totalStat_ = label({}, "totalStat");
    masteredStat_ = label({}, "masteredStat");
    const QList<QPair<QString, QLabel *>> metrics{
        {QStringLiteral("К повторению"), dueStat_},
        {QStringLiteral("Всего карточек"), totalStat_},
        {QStringLiteral("В пятой коробке"), masteredStat_}
    };
    for (const auto &metric : metrics) {
        auto *tile = new QFrame;
        tile->setObjectName("tile");
        auto *content = new QVBoxLayout(tile);
        content->setContentsMargins(15, 8, 15, 9);
        content->setSpacing(1);
        metric.second->setProperty("role", "metric");
        content->addWidget(metric.second);
        content->addWidget(label(metric.first, "muted"));
        stats->addWidget(tile, 1);
    }
    layout->addLayout(stats);

    auto *tabs = new QTabWidget;
    tabs->setObjectName("views");
    tabs->addTab(buildReviewPage(), QStringLiteral("Повторение"));
    tabs->addTab(buildLibraryPage(), QStringLiteral("Словарь"));
    layout->addWidget(tabs, 1);
    setCentralWidget(body);
    statusBar()->showMessage(store_.writable()
        ? QStringLiteral("Интервалы по коробкам · 1, 2, 4, 8 и 16 дней")
        : QStringLiteral("Хранилище недоступно для записи"));
    setStyleSheet(R"(
        QMainWindow, QDialog { background: #edf2ef; }
        QLabel, QPushButton, QLineEdit, QTableWidget, QTabBar, QStatusBar { color: #172d28; }
        QLabel#brand { font-size: 34px; font-weight: 800; color: #12392e; }
        QLabel#muted, QLabel#reviewStatus { color: #416458; }
        QLabel[role="metric"] { font-size: 25px; font-weight: 700; }
        QFrame#tile, QFrame#studyCard {
            background: #fffefa; border: 1px solid #ccdcd4; border-radius: 12px;
        }
        QFrame#studyCard { background: #fffefa; }
        QScrollArea#cardScroll, QWidget#cardContent, QWidget#qt_scrollarea_viewport {
            background: #fffefa; border: 0;
        }
        QLabel#prompt { font-size: 27px; font-weight: 750; color: #163a30; }
        QLabel#answer { font-size: 22px; font-weight: 650; color: #24674f; }
        QLabel#example { color: #416458; }
        QTabWidget::pane { border: 1px solid #ccdcd4; background: #f6f9f6; border-radius: 8px; }
        QTabBar::tab { background: #e2ebe5; padding: 9px 22px; margin-right: 4px;
                       border-top-left-radius: 8px; border-top-right-radius: 8px; }
        QTabBar::tab:selected { background: #276650; color: white; }
        QPushButton, QLineEdit { background: #fffefa; border: 1px solid #adc6b9;
                                border-radius: 8px; padding: 7px 12px; }
        QPushButton:hover { background: #dcece3; }
        QPushButton[role="primary"] { background: #276650; color: white; border-color: #276650;
                                      font-weight: 650; }
        QPushButton[role="primary"]:hover { background: #1c523e; }
        QPushButton:disabled, QPushButton[role="primary"]:disabled {
            color: #53665e; background: #e7ece9; border-color: #cbd6d0;
        }
        QPushButton:focus, QLineEdit:focus { border: 2px solid #28775b; padding: 6px 11px; }
        QProgressBar { background: #dde9e1; border: 0; border-radius: 4px; max-height: 7px; }
        QProgressBar::chunk { background: #448865; border-radius: 4px; }
        QTableWidget { background: #fffefa; alternate-background-color: #eef5ef;
                       border: 1px solid #ccdcd4; selection-background-color: #276650; }
        QHeaderView::section { color: #173c30; background: #e3ede6; padding: 6px;
                               border: 0; border-right: 1px solid #ccdcd4; }
    )");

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
    auto *page = new QWidget;
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(20, 16, 20, 20);
    layout->setSpacing(12);
    reviewStatus_ = label({}, "reviewStatus");
    layout->addWidget(reviewStatus_);
    progress_ = new QProgressBar;
    progress_->setTextVisible(false);
    progress_->setAccessibleName(QStringLiteral("Ход занятия"));
    layout->addWidget(progress_);

    auto *card = new QFrame;
    card->setObjectName("studyCard");
    auto *cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(16, 10, 16, 10);
    auto *scroll = new QScrollArea;
    scroll->setObjectName("cardScroll");
    scroll->setWidgetResizable(true);
    auto *content = new QWidget;
    content->setObjectName("cardContent");
    auto *inside = new QVBoxLayout(content);
    inside->setContentsMargins(20, 14, 20, 14);
    inside->setSpacing(10);
    inside->addStretch();
    prompt_ = label({}, "prompt");
    answer_ = label({}, "answer");
    example_ = label({}, "example");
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
    start_ = button(QStringLiteral("Начать повторение"), "start", "primary");
    reveal_ = button(QStringLiteral("Показать перевод"), "reveal", "primary");
    again_ = button(QStringLiteral("Не помню"), "again");
    remember_ = button(QStringLiteral("Помню"), "remember", "primary");
    for (auto *action : {start_, reveal_, again_, remember_})
        actions->addWidget(action);
    actions->addStretch();
    layout->addLayout(actions);
    connect(start_, &QPushButton::clicked, this, &MainWindow::startReview);
    connect(reveal_, &QPushButton::clicked, this, &MainWindow::reveal);
    connect(again_, &QPushButton::clicked, this, [this] { grade(Grade::Again); });
    connect(remember_, &QPushButton::clicked, this, [this] { grade(Grade::Remembered); });
    return page;
}

QWidget *MainWindow::buildLibraryPage()
{
    auto *page = new QWidget;
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(20, 16, 20, 16);
    auto *toolbar = new QHBoxLayout;
    search_ = new QLineEdit;
    search_->setPlaceholderText(QStringLiteral("Поиск по слову, переводу или примеру"));
    search_->setAccessibleName(QStringLiteral("Поиск карточек"));
    search_->setClearButtonEnabled(true);
    auto *samples = button(QStringLiteral("Загрузить примеры"), "samples");
    auto *add = button(QStringLiteral("Добавить карточку"), "add", "primary");
    toolbar->addWidget(search_, 1);
    toolbar->addWidget(samples);
    toolbar->addWidget(add);
    layout->addLayout(toolbar);

    table_ = new QTableWidget(0, 4);
    table_->setObjectName("cards");
    table_->setAccessibleName(QStringLiteral("Словарь"));
    table_->setHorizontalHeaderLabels({QStringLiteral("Слово"), QStringLiteral("Перевод"),
                                       QStringLiteral("Коробка"), QStringLiteral("Следующая дата")});
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->setSelectionMode(QAbstractItemView::SingleSelection);
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table_->setAlternatingRowColors(true);
    table_->setShowGrid(false);
    table_->verticalHeader()->hide();
    table_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table_->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    table_->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    layout->addWidget(table_, 1);

    auto *actions = new QHBoxLayout;
    actions->addStretch();
    edit_ = button(QStringLiteral("Редактировать"), "edit");
    remove_ = button(QStringLiteral("Удалить"), "remove");
    actions->addWidget(edit_);
    actions->addWidget(remove_);
    layout->addLayout(actions);
    add->setEnabled(store_.writable());
    samples->setEnabled(store_.writable());
    connect(search_, &QLineEdit::textChanged, this, &MainWindow::refreshLibrary);
    connect(add, &QPushButton::clicked, this, [this] { editCard(true); });
    connect(edit_, &QPushButton::clicked, this, [this] { editCard(false); });
    connect(table_, &QTableWidget::cellDoubleClicked, this, [this] {
        if (store_.writable())
            editCard(false);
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
    refreshLibrary();
    renderReview();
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
    table_->setRowCount(0);
    for (const auto &card : store_.cards()) {
        const auto &text = card.text;
        if (!text.word.contains(query, Qt::CaseInsensitive)
            && !text.translation.contains(query, Qt::CaseInsensitive)
            && !text.example.contains(query, Qt::CaseInsensitive))
            continue;
        const int row = table_->rowCount();
        table_->insertRow(row);
        auto *word = new QTableWidgetItem(text.word);
        word->setData(Qt::UserRole, card.id);
        word->setToolTip(text.word);
        table_->setItem(row, 0, word);
        auto *translation = new QTableWidgetItem(text.translation);
        translation->setToolTip(text.translation);
        table_->setItem(row, 1, translation);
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
    reviewStatus_->setText(sessionStarted_ ? QStringLiteral("Итоги занятия") : QStringLiteral("Повторение слов"));
    if (sessionStarted_) {
        prompt_->setText(QStringLiteral("Занятие завершено\nВспомнили %1 из %2")
                         .arg(remembered_).arg(position_));
    } else if (due) {
        prompt_->setText(QStringLiteral("Есть карточки к повторению"));
    } else if (cards.isEmpty()) {
        prompt_->setText(QStringLiteral("Добавьте карточки во вкладке «Словарь»"));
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

void MainWindow::editCard(bool create)
{
    const auto id = selectedCard();
    const auto *card = create ? nullptr : store_.find(id);
    if (!create && !card)
        return;
    const CardText existing = card ? card->text : CardText{};

    QDialog dialog(this);
    dialog.setWindowTitle(create ? QStringLiteral("Добавление карточки") : QStringLiteral("Редактирование карточки"));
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
    if (!create) {
        auto *hint = label(QStringLiteral("При изменении слова или перевода карточка вернётся в первую коробку."));
        hint->setWordWrap(true);
        form->addRow(hint);
    }
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel);
    buttons->button(QDialogButtonBox::Save)->setText(QStringLiteral("Сохранить"));
    buttons->button(QDialogButtonBox::Cancel)->setText(QStringLiteral("Отмена"));
    form->addRow(buttons);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
        const CardText entered{word->text(), translation->text(), example->text()};
        const auto today = QDate::currentDate();
        const auto error = create ? store_.add(entered, today) : store_.edit(id, entered, today);
        if (error.isEmpty())
            dialog.accept();
        else
            QMessageBox::warning(&dialog, "LexiBox", error);
    });
    if (dialog.exec() == QDialog::Accepted) {
        if (position_ < queue_.size() && queue_.at(position_) == id)
            revealed_ = false;
        refresh();
    }
}

void MainWindow::removeCard()
{
    const auto id = selectedCard();
    const auto *card = store_.find(id);
    if (!card)
        return;
    QMessageBox confirm(QMessageBox::Question, "LexiBox", {}, QMessageBox::NoButton, this);
    confirm.setTextFormat(Qt::PlainText);
    confirm.setText(QStringLiteral("Удалить карточку «%1»?").arg(card->text.word));
    auto *yes = confirm.addButton(QStringLiteral("Удалить"), QMessageBox::AcceptRole);
    auto *no = confirm.addButton(QStringLiteral("Отмена"), QMessageBox::RejectRole);
    confirm.setDefaultButton(no);
    confirm.exec();
    if (confirm.clickedButton() == yes && !showError(store_.remove(id)))
        refresh();
}

bool MainWindow::showError(const QString &error)
{
    if (error.isEmpty())
        return false;
    QMessageBox::warning(this, "LexiBox", error);
    return true;
}
