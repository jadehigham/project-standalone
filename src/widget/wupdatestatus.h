#pragma once

#include "widget/wlabel.h"

class QDomNode;
class SkinContext;

/// What the UPDATES page of the settings has to say, see SoftwareUpdate
class WUpdateStatus : public WLabel {
    Q_OBJECT
  public:
    explicit WUpdateStatus(QWidget* pParent = nullptr);

    void setup(const QDomNode& node, const SkinContext& context) override;
};
