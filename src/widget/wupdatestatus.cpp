#include "widget/wupdatestatus.h"

#include "moc_wupdatestatus.cpp"
#include "preferences/softwareupdate.h"

WUpdateStatus::WUpdateStatus(QWidget* pParent)
        : WLabel(pParent) {
}

void WUpdateStatus::setup(const QDomNode& node, const SkinContext& context) {
    WLabel::setup(node, context);
    if (SoftwareUpdate* pUpdate = SoftwareUpdate::tryInstance()) {
        setText(pUpdate->status());
        connect(pUpdate, &SoftwareUpdate::statusChanged, this, [this](const QString& status) {
            setText(status);
        });
    }
}
