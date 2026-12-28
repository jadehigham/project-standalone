#include "widget/pageupdategate.h"

#include <QCoreApplication>
#include <QEvent>
#include <QPointer>
#include <QTimer>
#include <QWidget>

namespace mixxx {

void holdPageUpdates(QWidget* pWidget) {
    QWidget* pWindow = pWidget->window();
    // Updates are also off while something else holds them. Leave it to that.
    if (!pWindow->isVisible() || !pWindow->updatesEnabled()) {
        return;
    }
    pWindow->setUpdatesEnabled(false);
    // The timer fires after the current event is handled completely, no matter
    // which of the involved widgets reacts first.
    QTimer::singleShot(0, pWindow, [pWindow = QPointer<QWidget>(pWindow)] {
        // Showing a child posts a layout request to its parent, which can
        // resize children that post requests of their own.
        QCoreApplication::sendPostedEvents(nullptr, QEvent::LayoutRequest);
        if (pWindow) {
            pWindow->setUpdatesEnabled(true);
            // A paint request that was already pending may have been delivered
            // while updates were off. Qt drops it but keeps the widgets marked
            // as waiting for it, so that update() alone never paints again.
            // repaint() paints them in any case.
            pWindow->repaint();
        }
    });
}

} // namespace mixxx
