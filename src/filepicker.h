#pragma once

#include <QObject>
#include <QString>

// Abstract folder picker so tests can inject a fake without touching D-Bus.
// Adapted from Omacut's FilePicker (MIT, David Heinemeier Hansson).
class FilePicker : public QObject {
    Q_OBJECT

public:
    explicit FilePicker(QObject *parent = nullptr) : QObject(parent) {}
    virtual ~FilePicker() = default;

    virtual void chooseDirectory(const QString &currentFolder) = 0;

signals:
    void directorySelected(const QString &path);
    void failed(const QString &message);
};
