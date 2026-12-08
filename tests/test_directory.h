#pragma once

#include <QDir>
#include <QUuid>

class TestDirectory final {
public:
    TestDirectory()
        : path_(QDir::temp().filePath(QStringLiteral("lexibox-test-")
                                    + QUuid::createUuid().toString(QUuid::WithoutBraces))),
          valid_(QDir().mkdir(path_)) {}

    ~TestDirectory()
    {
        if (valid_)
            QDir(path_).removeRecursively();
    }

    TestDirectory(const TestDirectory &) = delete;
    TestDirectory &operator=(const TestDirectory &) = delete;

    bool isValid() const { return valid_; }
    const QString &path() const { return path_; }
    QString filePath(const QString &name) const { return QDir(path_).filePath(name); }

private:
    QString path_;
    bool valid_;
};
