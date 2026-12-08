#pragma once

#include "flashcards.h"

#include <QMainWindow>

class QLabel;
class QGroupBox;
class QLineEdit;
class QProgressBar;
class QPushButton;
class QTableWidget;

class MainWindow final : public QMainWindow {
public:
    explicit MainWindow(CardStore &store);

private:
    QWidget *buildReviewPage();
    QWidget *buildLibraryPage();
    void refresh();
    void refreshLibrary();
    void renderReview();
    void startReview();
    void finishReview();
    void reveal();
    void grade(Grade value);
    void editCard();
    void removeCard();
    QUuid selectedCard() const;
    bool showError(const QString &error);

    CardStore &store_;
    QList<QUuid> queue_;
    qsizetype position_ = 0;
    int remembered_ = 0;
    bool sessionStarted_ = false;
    bool revealed_ = false;
    QDate shownDate_;
    QLabel *dueStat_;
    QLabel *totalStat_;
    QLabel *masteredStat_;
    QLabel *reviewStatus_;
    QLabel *prompt_;
    QLabel *answer_;
    QLabel *example_;
    QProgressBar *progress_;
    QPushButton *start_;
    QPushButton *finish_;
    QPushButton *reveal_;
    QPushButton *again_;
    QPushButton *remember_;
    QPushButton *edit_;
    QPushButton *remove_;
    QLineEdit *search_;
    QLabel *translationHint_;
    QGroupBox *libraryActions_;
    QTableWidget *table_;
};
