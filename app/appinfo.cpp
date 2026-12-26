#include "appinfo.h"
#include "helpers.h"

#include "resources/config.h"

#include <QCoreApplication>

namespace PianoBooster {

/*!
 * \class AppInfo
 * \brief Exposes application metadata to QML views.
 */

AppInfo::AppInfo(QObject *parent)
    : QObject(parent)
{
}

/*!
 * \brief Returns the singleton instance for QML.
 */
AppInfo *AppInfo::create(QQmlEngine *qmlEngine, QJSEngine *engine)
{
    return dataObjectFromProperty<AppInfo>(qmlEngine, engine);
}

/*!
 * \brief Returns the application name configured via QCoreApplication.
 */
QString AppInfo::name() const
{
    return QCoreApplication::applicationName();
}

/*!
 * \brief Returns the application version configured via QCoreApplication.
 */
QString AppInfo::version() const
{
    return QCoreApplication::applicationVersion();
}

/*!
 * \brief Returns the application description from config header.
 */
QString AppInfo::description() const
{
    return QStringLiteral(APP_DESCRIPTION);
}

/*!
 * \brief Returns the application author from config header.
 */
QString AppInfo::author() const
{
    return QStringLiteral(APP_AUTHOR);
}

/*!
 * \brief Returns the project repository URL from config header.
 */
QString AppInfo::url() const
{
    return QStringLiteral(APP_URL);
}

} // namespace PianoBooster
