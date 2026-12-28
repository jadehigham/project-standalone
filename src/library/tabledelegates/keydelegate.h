#pragma once

#include "library/tabledelegates/defaultdelegate.h"

/// Paints the Key column with a green box around the keys that go with the
/// playing track (TrackModel::kKeyMatchRole). Every other key is plain text.
class KeyDelegate : public DefaultDelegate {
    Q_OBJECT
  public:
    explicit KeyDelegate(QTableView* pTableView);

    void paint(QPainter* pPainter,
            const QStyleOptionViewItem& option,
            const QModelIndex& index) const override;
};
