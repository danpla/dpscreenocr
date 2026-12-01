#pragma once

#include <QByteArray>
#include <QList>

#include "dpso_ocr/dpso_ocr.h"

#include "lang_manager/install_mode.h"


class QWidget;


namespace ui::qt::langManager {


void install(
    QWidget* parent,
    DpsoOcrLangManager* langManager,
    const QList<QByteArray>& langCodes,
    InstallMode installMode);


}
