// SPDX-License-Identifier: GPL-3.0-or-later
#include "update/android_installer.h"

#include <QCoreApplication>
#include <QJniObject>

// packaging/android/src/io/github/pauldoenicke/owlmate/AppInstall.java
Q_DECLARE_JNI_CLASS(AppInstall, "io/github/pauldoenicke/owlmate/AppInstall")

void AndroidInstaller::install(const QString &file, const QByteArray &)
{
    const QJniObject activity = QNativeInterface::QAndroidApplication::context();
    const jint answer = QtJniTypes::AppInstall::callStaticMethod<jint>("install", activity.object<jobject>(), file);
    InstallResult result{InstallResult::Kind::Failed, {UpdateError::Code::StartFailed, file}};
    if (answer == 0)
        result = {InstallResult::Kind::HandedOver};
    else if (answer == 1)
        result = {InstallResult::Kind::NeedsPermission};
    QMetaObject::invokeMethod(this, [this, result] { emit finished(result); }, Qt::QueuedConnection);
}
