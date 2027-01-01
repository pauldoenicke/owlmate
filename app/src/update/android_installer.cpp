// SPDX-License-Identifier: GPL-3.0-or-later
#include "update/android_installer.h"
#include "update/android_install_call.h"

#include <QCoreApplication>
#include <QJniEnvironment>
#include <QJniObject>

void AndroidInstaller::install(const QString &file, const QByteArray &sha256)
{
    startChecked(file, sha256, [this, file] {
        const QJniObject activity = QNativeInterface::QAndroidApplication::context();
        QJniEnvironment environment;
        jint answer = static_cast<jint>(AndroidInstallAnswer::Failed);
        // install() needs an Activity, for example not a Service.
        if (activity.isValid() && QNativeInterface::QAndroidApplication::isActivityContext()) {
            answer = QJniObject::callStaticMethod<jint>(kAppInstallClass, kAppInstallMethod, kAppInstallSignature, activity.object(),
                                                        QJniObject::fromString(file).object<jstring>());
        }
        // A missing method or an exception in Java counts as a failure, never as a success.
        if (environment.checkAndClearExceptions())
            answer = static_cast<jint>(AndroidInstallAnswer::Failed);
        InstallResult result{InstallResult::Kind::Failed, {UpdateError::Code::StartFailed, file}};
        if (answer == static_cast<jint>(AndroidInstallAnswer::HandedOver))
            result = {InstallResult::Kind::HandedOver};
        else if (answer == static_cast<jint>(AndroidInstallAnswer::NeedsPermission))
            result = {InstallResult::Kind::NeedsPermission};
        emit finished(result);
    });
}
