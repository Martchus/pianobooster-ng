#ifndef PIANOBOOSTER_APPINFO_H
#define PIANOBOOSTER_APPINFO_H

#include <QObject>
#include <QString>
#include <qqmlintegration.h>

QT_FORWARD_DECLARE_CLASS(QQmlEngine)
QT_FORWARD_DECLARE_CLASS(QJSEngine)

namespace PianoBooster {

/*!
 * \brief Exposes application metadata to QML.
 */
class AppInfo : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(QString name READ name CONSTANT)
    Q_PROPERTY(QString version READ version CONSTANT)
    Q_PROPERTY(QString description READ description CONSTANT)
    Q_PROPERTY(QString author READ author CONSTANT)
    Q_PROPERTY(QString url READ url CONSTANT)

public:
    explicit AppInfo(QObject *parent);
    static AppInfo *create(QQmlEngine *qmlEngine, QJSEngine *engine);

    QString name() const;
    QString version() const;
    QString description() const;
    QString author() const;
    QString url() const;
};

} // namespace PianoBooster

#endif // PIANOBOOSTER_APPINFO_H
