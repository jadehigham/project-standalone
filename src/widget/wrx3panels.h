#pragma once

#include <QList>
#include <QPointer>
#include <QRect>
#include <QString>
#include <QStringList>
#include <QTimer>

#include "widget/wwidget.h"

class QDomNode;
class QTableView;
class RecordingManager;
class SkinContext;
class WSearchLineEdit;

// Panels of the RX3 skin that show data no skin control carries (drives, files
// on a drive) or that type text. They are painted by hand: no child widgets,
// no pixmaps, and a repaint only when what they show changes.

/// A panel made of rectangles to paint and tap.
class WRx3Panel : public WWidget {
    Q_OBJECT
  public:
    explicit WRx3Panel(QWidget* pParent = nullptr);

    void setup(const QDomNode& node, const SkinContext& context);

  protected:
    void paintEvent(QPaintEvent* pEvent) override;
    void mousePressEvent(QMouseEvent* pEvent) override;
    void mouseReleaseEvent(QMouseEvent* pEvent) override;

    /// Paints everything and calls addTarget() for each part that can be tapped.
    virtual void paintPanel(QPainter* pPainter) = 0;
    virtual void tapped(int id) = 0;

    void addTarget(int id, const QRect& rect);
    bool isPressed(int id) const {
        return m_pressedId == id;
    }
    void paintButton(QPainter* pPainter,
            int id,
            const QRect& rect,
            const QString& text,
            const QColor& fill,
            const QColor& textColor,
            int pixelSize);
    /// The touch no longer counts as a tap.
    void cancelPress();
    static void paintUsbIcon(QPainter* pPainter, const QRect& rect);

  private:
    struct Target {
        int id;
        QRect rect;
    };
    int targetAt(const QPoint& pos) const;

    QList<Target> m_targets;
    int m_pressedId;
};

/// The SOURCE screen: the mounted drives, and for the selected one its library,
/// free space, "record to this USB" and eject.
class WRx3Source : public WRx3Panel {
    Q_OBJECT
  public:
    explicit WRx3Source(QWidget* pParent = nullptr);

  protected:
    void paintPanel(QPainter* pPainter) override;
    void tapped(int id) override;
    void showEvent(QShowEvent* pEvent) override;

  private slots:
    void refreshDrives();

  private:
    struct Row {
        QString label;
        QString mountPoint;
        bool hasRekordbox;
        int songs;
        int playlists;
        qint64 bytesTotal;
        qint64 bytesFree;
        bool isLibraryDamaged;
    };
    QList<Row> m_rows;
    int m_selected;
    // First tap on EJECT arms it, a second one within a few seconds ejects.
    QTimer m_ejectArmed;
    bool m_ejecting;
};

/// The REC screen: elapsed time, start/stop, the drive it writes to and the
/// recordings already on it.
class WRx3Record : public WRx3Panel {
    Q_OBJECT
  public:
    WRx3Record(QWidget* pParent, RecordingManager* pRecordingManager);

  protected:
    void paintPanel(QPainter* pPainter) override;
    void tapped(int id) override;
    void showEvent(QShowEvent* pEvent) override;

  private slots:
    void refreshFiles();

  private:
    struct File {
        QString name;
        QString length;
        QString size;
    };
    QList<File> m_files;
    int m_page;
    QString m_duration;
    RecordingManager* m_pRecordingManager;
};

/// On-screen keyboard typing into the skin's search box.
class WRx3Keyboard : public WRx3Panel {
    Q_OBJECT
  public:
    explicit WRx3Keyboard(QWidget* pParent = nullptr);

  protected:
    void paintPanel(QPainter* pPainter) override;
    void tapped(int id) override;

  private:
    WSearchLineEdit* searchBox();

    QPointer<WSearchLineEdit> m_pSearchBox;
    bool m_digits;
};

/// LOAD 1 / LOAD 2 at the right end of a track table's selected row.
class WRx3LoadButtons : public WRx3Panel {
    Q_OBJECT
  public:
    explicit WRx3LoadButtons(QTableView* pTable);

    bool eventFilter(QObject* pObject, QEvent* pEvent) override;

  protected:
    void paintPanel(QPainter* pPainter) override;
    void tapped(int id) override;

  private slots:
    void follow();

  private:
    void watchSelection();

    QTableView* m_pTable;
    QPointer<QObject> m_pWatchedSelection;
};
