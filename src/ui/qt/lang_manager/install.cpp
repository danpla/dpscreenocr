#include "lang_manager/install.h"

#include <algorithm>

#include <QDialog>
#include <QDialogButtonBox>
#include <QFontMetrics>
#include <QLabel>
#include <QProgressBar>
#include <QPushButton>
#include <QVBoxLayout>

#include "dpso_utils/dpso_utils.h"
#include "ui_common/ui_common.h"

#include "lang_manager/lang_op_status_error.h"
#include "utils.h"


#define _(S) uiTranslate(S)


namespace ui::qt::langManager {
namespace {


// Qt already has QProgressDialog, but its default behavior makes it
// hard (if not impossible) to show confirmation before canceling the
// operation.
class InstallDialog : public QDialog {
    Q_OBJECT
public:
    InstallDialog(
        QWidget* parent,
        DpsoOcrLangManager* langManager,
        const QList<QByteArray>& langCodes,
        InstallMode installMode);

    void reject() override
    {
        if (!confirmCancellation())
            return;

        dpsoOcrLangManagerCancelInstall(langManager);
        QDialog::reject();
    }

    void done(int r) override
    {
        if (timerId != 0) {
            killTimer(timerId);
            timerId = 0;
        }

        QDialog::done(r);
    }
protected:
    void timerEvent(QTimerEvent* event) override;
private:
    DpsoOcrLangManager* langManager;
    const QList<QByteArray>& langCodes;
    qsizetype activeLangCodeIdx{-1};
    InstallMode installMode;
    QLabel* label;
    QProgressBar* progressBar;
    int timerId;

    bool confirmCancellation();
    QString getProgressText(qsizetype langCodeIdx) const;
};


InstallDialog::InstallDialog(
        QWidget* parent,
        DpsoOcrLangManager* langManager,
        const QList<QByteArray>& langCodes,
        InstallMode installMode)
    : QDialog{
        parent,
        Qt::WindowTitleHint
            | Qt::WindowSystemMenuHint
            | Qt::WindowCloseButtonHint}
    , langManager{langManager}
    , langCodes{langCodes}
    , installMode{installMode}
{
    setWindowTitle(uiAppName);

    label = new QLabel();
    label->setAlignment(Qt::AlignHCenter);

    int maxTextW{};
    const auto labelFontMetrics = label->fontMetrics();
    for (qsizetype i{}; i < langCodes.size(); ++i)
        maxTextW = std::max(
            maxTextW,
            // We use size() instead of horizontalAdvance() to support
            // Qt versions older than 5.11.
            labelFontMetrics.size(
                Qt::TextSingleLine, getProgressText(i)).width());

    label->setMinimumWidth(maxTextW);

    progressBar = new QProgressBar();

    auto* buttonBox = new QDialogButtonBox();
    QObject::connect(
        buttonBox, &QDialogButtonBox::rejected,
        this, &InstallDialog::reject);

    auto* cancelButton = buttonBox->addButton(
        _("Cancel\342\200\246"), QDialogButtonBox::RejectRole);
    cancelButton->setDefault(true);

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(label);
    layout->addWidget(progressBar);
    layout->addWidget(buttonBox);

    timerId = startTimer(1000 / 30);
}


bool InstallDialog::confirmCancellation()
{
    if (installMode == InstallMode::install)
        return confirmDestructiveAction(
            this,
            _("Are you sure you want to cancel the installation?"),
            _("Continue installation"),
            _("Cancel installation"));

    return confirmDestructiveAction(
        this,
        _("Are you sure you want to cancel the update?"),
        _("Continue updating"),
        _("Cancel update"));
}


void InstallDialog::timerEvent(QTimerEvent* /*event*/)
{
    Q_ASSERT(activeLangCodeIdx >= -1);
    Q_ASSERT(activeLangCodeIdx < langCodes.size());

    // Check activeLangCodeIdx to make sure we are going to handle the
    // installation started from InstallDialog rather than somewhere
    // outside.
    if (activeLangCodeIdx != -1) {
        const auto progress = dpsoOcrLangManagerGetInstallProgress(
            langManager);
        if (progress != -1) {
            progressBar->setValue(
                (activeLangCodeIdx * 100 + progress)
                / langCodes.size());
            return;
        }

        DpsoOcrLangOpStatus installStatus;
        dpsoOcrLangManagerGetInstallStatus(
            langManager, &installStatus);

        if (dpsoOcrLangOpStatusIsError(installStatus.code)) {
            showLangOpStatusError(
                this,
                installMode == InstallMode::install
                    ? _("An error occurred while installing "
                        "languages")
                    : _("An error occurred while updating languages"),
                installStatus);
            accept();
            return;
        }
    }

    if (activeLangCodeIdx + 1 == langCodes.size()) {
        accept();
        return;
    }

    ++activeLangCodeIdx;

    const auto langIdx = dpsoOcrLangManagerGetLangIdx(
        langManager, langCodes[activeLangCodeIdx].data());

    if (!dpsoOcrLangManagerStartInstall(langManager, langIdx)) {
        showError(this, "Can't start installation", dpsoGetError());
        accept();
        return;
    }

    label->setText(getProgressText(activeLangCodeIdx));
}


QString InstallDialog::getProgressText(qsizetype langCodeIdx) const
{
    Q_ASSERT(langCodeIdx >= 0);
    Q_ASSERT(langCodeIdx < langCodes.size());

    const auto* langCode = langCodes[langCodeIdx].data();

    const auto* langName = dpsoOcrLangManagerGetLangName(
        langManager,
        dpsoOcrLangManagerGetLangIdx(langManager, langCode));

    return strNFormat(
        installMode == InstallMode::install
            ? _("Installing \342\200\234{name}\342\200\235 "
                "({current}/{total})")
            : _("Updating \342\200\234{name}\342\200\235 "
                "({current}/{total})"),
        {
            {"name", *langName ? uiTranslate(langName) : langCode},
            {"current", langCodeIdx + 1},
            {"total", langCodes.size()}});
}


}


void install(
    QWidget* parent,
    DpsoOcrLangManager* langManager,
    const QList<QByteArray>& langCodes,
    InstallMode installMode)
{
    InstallDialog dialog(parent, langManager, langCodes, installMode);
    dialog.exec();
}


}


#include "lang_manager/install.moc"
