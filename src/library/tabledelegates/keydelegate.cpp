#include "library/tabledelegates/keydelegate.h"

#include <QPainter>

#include "library/harmonicmatch.h"
#include "library/trackmodel.h"
#include "moc_keydelegate.cpp"
#include "util/painterscope.h"

KeyDelegate::KeyDelegate(QTableView* pTableView)
        : DefaultDelegate(pTableView) {
}

void KeyDelegate::paint(QPainter* pPainter,
        const QStyleOptionViewItem& option,
        const QModelIndex& index) const {
    if (!index.data(TrackModel::kKeyMatchRole).toBool()) {
        DefaultDelegate::paint(pPainter, option, index);
        return;
    }
    QStyleOptionViewItem opt = option;
    initStyleOption(&opt, index);
    const QString text = opt.text;
    if (opt.state & QStyle::State_Selected) {
        pPainter->fillRect(opt.rect, opt.palette.highlight());
    }
    PainterScope painterScope(pPainter);
    const QRect box = opt.rect.adjusted(2, 6, -4, -6);
    pPainter->fillRect(box, HarmonicMatch::kMatchColor);
    QFont font = opt.font;
    font.setWeight(QFont::DemiBold);
    pPainter->setFont(font);
    pPainter->setPen(Qt::black);
    pPainter->drawText(box, Qt::AlignCenter | Qt::TextSingleLine, text);
}
