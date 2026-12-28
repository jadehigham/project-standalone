#include "widget/pageupdategate.h"

#include <gtest/gtest.h>

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QPaintEvent>
#include <QTimer>
#include <QWidget>

#include "test/mixxxtest.h"

namespace {

class PaintCounter : public QWidget {
  public:
    using QWidget::QWidget;
    int paints = 0;

  protected:
    void paintEvent(QPaintEvent*) override {
        ++paints;
    }
};

void processEventsFor(int millis) {
    QElapsedTimer timer;
    timer.start();
    while (timer.elapsed() < millis) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
    }
}

class PageUpdateGateTest : public MixxxTest {
  protected:
    void SetUp() override {
        m_window.resize(100, 100);
        m_pChild = new PaintCounter(&m_window);
        m_pChild->resize(50, 50);
        m_window.show();
        processEventsFor(100);
        ASSERT_GT(m_pChild->paints, 0);
        m_pChild->paints = 0;
    }

    QWidget m_window;
    PaintCounter* m_pChild = nullptr;
};

TEST_F(PageUpdateGateTest, PaintsAfterTheChange) {
    mixxx::holdPageUpdates(m_pChild);
    EXPECT_FALSE(m_window.updatesEnabled());
    processEventsFor(50);
    EXPECT_TRUE(m_window.updatesEnabled());
    EXPECT_GT(m_pChild->paints, 0);
}

// Qt drops a paint request that arrives while updates are off, but goes on to
// believe that one is on its way. BiteDJ 0.8 and 0.9 then never painted again
// and stayed on the loading screen.
TEST_F(PageUpdateGateTest, PaintsWhenARequestWasAlreadyPending) {
    m_pChild->update();
    // Delivered in the same pass as the paint request, just before it
    QMetaObject::invokeMethod(
            &m_window, [this] { mixxx::holdPageUpdates(m_pChild); }, Qt::QueuedConnection);
    processEventsFor(50);
    EXPECT_GT(m_pChild->paints, 0);

    m_pChild->paints = 0;
    m_pChild->update();
    processEventsFor(50);
    EXPECT_GT(m_pChild->paints, 0);
}

} // namespace
