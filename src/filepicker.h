#pragma once

#include <QList>
#include <QObject>
#include <QUrl>

// Abstract so tests can hand the backend a fake picker instead of the portal.
class FilePicker : public QObject {
    Q_OBJECT

public:
    explicit FilePicker(QObject *parent = nullptr) : QObject(parent) {}
    virtual ~FilePicker() = default;

    virtual void openFiles() = 0;
    virtual void openFolder() = 0;

signals:
    void selected(const QList<QUrl> &urls);
    void failed(const QString &message);
};
