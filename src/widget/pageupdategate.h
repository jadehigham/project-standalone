#pragma once

class QWidget;

namespace mixxx {

/// Holds back all painting of pWidget's window until everything that the
/// current event has set in motion (hiding and showing widgets, layouts) is
/// done, and then paints the result once. Without it a page change on a slow
/// computer is visible as a series of half finished pages.
/// May be called any number of times for the same change.
void holdPageUpdates(QWidget* pWidget);

} // namespace mixxx
