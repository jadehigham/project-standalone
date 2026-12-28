#pragma once

#include <QCache>
#include <QObject>
#include <QPixmap>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QThreadPool>
#include <QTimer>

#include "library/tabledelegates/tableitemdelegate.h"

/// Bite DJ: the small pictures in the track list of a rekordbox drive, the
/// cover and the preview waveform. Rekordbox stores both on the drive: covers
/// as 80x80 JPEGs, the waveform as 1200 columns in the ANLZ `.EXT` (PWV4), or
/// as 400 one-colour columns in the `.DAT` (PWAV) of older exports.
///
/// Nothing is read while a row is painted. A picture that is not in memory yet
/// is requested from a single low-priority thread, the row last painted first,
/// and the view repaints when some have arrived. Requests for rows that have
/// been scrolled past are dropped.
///
/// GUI thread only.
class RekordboxPreviews : public QObject {
    Q_OBJECT
  public:
    enum class Kind {
        Cover,
        Waveform,
    };

    static RekordboxPreviews& instance();

    /// The picture for `path`, or null if there is none or it is not here yet.
    /// With `load` it is requested in that case. `*pMissing` is set when the
    /// picture is still to come, and cleared when the drive has none.
    const QPixmap* get(Kind kind,
            const QString& path,
            const QSize& size,
            bool load,
            bool* pMissing);

    /// Forget everything. Another drive may come back under the same path.
    void clear();

  signals:
    void loaded();

  private:
    RekordboxPreviews();
    void startNext();

    struct Request {
        QString key;
        Kind kind;
        QString path;
        QSize size;
    };

    QCache<QString, QPixmap> m_cache;
    QList<Request> m_requests;
    QThreadPool m_pool;
    QTimer m_loadedTimer;
    QString m_loadingKey;
    int m_generation = 0;
};

/// Draws one of them in a column whose value is the path of its file.
class RekordboxPreviewDelegate : public TableItemDelegate {
    Q_OBJECT
  public:
    RekordboxPreviewDelegate(QTableView* pTableView, RekordboxPreviews::Kind kind);

    void paintItem(QPainter* pPainter,
            const QStyleOptionViewItem& option,
            const QModelIndex& index) const override;

  public slots:
    /// While the list scrolls, only pictures already in memory are drawn.
    void slotCachedOnly(bool cachedOnly);

  private:
    const RekordboxPreviews::Kind m_kind;
    bool m_cachedOnly = false;
    mutable bool m_missed = false;
};
