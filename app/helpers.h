#ifndef PIANOBOOSTER_HELPERS_H
#define PIANOBOOSTER_HELPERS_H

#include <c++utilities/misc/traits.h>

#include <QJSEngine>
#include <QQmlEngine>

namespace PianoBooster {

CPP_UTILITIES_TRAITS_DEFINE_TYPE_CHECK(HasEngine, std::declval<T &>().setEngine(nullptr));

template <typename ExposedClass> void dataObjectToProperty(QQmlEngine *qmlEngine, ExposedClass *dataObject)
{
    qmlEngine->setProperty(ExposedClass::staticMetaObject.className(), QVariant::fromValue(dataObject));
    if constexpr (HasEngine<ExposedClass>()) {
        dataObject->setEngine(qmlEngine);
    }
}

template <typename ExposedClass> ExposedClass *dataObjectFromProperty(QQmlEngine *qmlEngine, QJSEngine *engine)
{
    Q_UNUSED(qmlEngine)
    auto *const dataObject = engine->property(ExposedClass::staticMetaObject.className()).template value<ExposedClass *>();
    if (dataObject) {
        QJSEngine::setObjectOwnership(dataObject, QJSEngine::CppOwnership);
    }
    return dataObject;
}

} // namespace PianoBooster

#endif // PIANOBOOSTER_HELPERS_H
