#pragma once

#include <QComboBox>

#include "widget/wbasewidget.h"

class QDomNode;
class SkinContext;

/// Picks the logo of the loading screen, see LoadingLogo
class WLogoSelector : public QComboBox, public WBaseWidget {
    Q_OBJECT
  public:
    explicit WLogoSelector(QWidget* pParent);

    void setup(const QDomNode& node, const SkinContext& context);

    void showPopup() override;
    void hidePopup() override;

  protected:
    void showEvent(QShowEvent* pEvent) override;

  private:
    void rebuild();
    void pick(int index);

    bool m_isOpen = false;
    bool m_isOutdated = false;
};
