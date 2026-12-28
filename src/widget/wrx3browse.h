#pragma once

#include <QElapsedTimer>
#include <QTimer>

#include "library/rx3browser.h"
#include "widget/wrx3panels.h"

// The parts of the RX3 skin's BROWSE page around the track table. What they
// show is in Rx3Browser.

/// A panel whose contents scroll with the finger and go on after a flick.
class WRx3ScrollPanel : public WRx3Panel {
    Q_OBJECT
  public:
    explicit WRx3ScrollPanel(QWidget* pParent);

  protected:
    void mousePressEvent(QMouseEvent* pEvent) override;
    void mouseMoveEvent(QMouseEvent* pEvent) override;
    void mouseReleaseEvent(QMouseEvent* pEvent) override;
    void wheelEvent(QWheelEvent* pEvent) override;
    void resizeEvent(QResizeEvent* pEvent) override;

    virtual int contentHeight() const = 0;
    int offset() const {
        return m_offset;
    }
    void setOffset(int offset);
    void stopScrolling();

  private:
    void flickOn();

    int m_offset;
    int m_pressY;
    int m_pressOffset;
    int m_lastY;
    bool m_scrolling;
    // Pixels per millisecond
    double m_speed;
    QElapsedTimer m_sinceMove;
    QTimer m_flick;
};

/// The categories on the left.
class WRx3BrowseRail : public WRx3ScrollPanel {
    Q_OBJECT
  public:
    WRx3BrowseRail(QWidget* pParent, Rx3Browser* pBrowser);

  protected:
    void paintPanel(QPainter* pPainter) override;
    void tapped(int id) override;
    int contentHeight() const override;
    void resizeEvent(QResizeEvent* pEvent) override;

  private slots:
    /// Scrolls to the open category.
    void showCategory();

  private:
    Rx3Browser* m_pBrowser;
};

/// Above the list: back, where we are, and a button for each USB drive.
class WRx3BrowseHeader : public WRx3Panel {
    Q_OBJECT
  public:
    WRx3BrowseHeader(QWidget* pParent, Rx3Browser* pBrowser);

  protected:
    void paintPanel(QPainter* pPainter) override;
    void tapped(int id) override;
    void showEvent(QShowEvent* pEvent) override;

  private slots:
    void refreshDrives();

  private:
    struct Drive {
        QString badge;
        QString label;
        QString mountPoint;
        /// Its rekordbox library is not read yet.
        bool reading;
    };
    Rx3Browser* m_pBrowser;
    QList<Drive> m_drives;
};

/// The artists, keys, playlists, ... of the open category.
class WRx3BrowseList : public WRx3ScrollPanel {
    Q_OBJECT
  public:
    WRx3BrowseList(QWidget* pParent, Rx3Browser* pBrowser);

    /// For the browse knob
    void moveSelection(int steps);
    void enterSelection();
    void back();

  protected:
    void paintPanel(QPainter* pPainter) override;
    void tapped(int id) override;
    int contentHeight() const override;
    void showEvent(QShowEvent* pEvent) override;
    void keyPressEvent(QKeyEvent* pEvent) override;
    void mousePressEvent(QMouseEvent* pEvent) override;
    void mouseMoveEvent(QMouseEvent* pEvent) override;
    void mouseReleaseEvent(QMouseEvent* pEvent) override;

  private slots:
    void slotPlaceChanged();
    void slotEntriesChanged();

  private:
    static bool canEnter(const Rx3Browser::Entry& entry);
    void layoutRows();
    void ensureVisible(int row);
    bool hasLetters() const;
    void jumpToLetter(int y);

    Rx3Browser* m_pBrowser;
    /// Top of each row, and the end of the last one
    QList<int> m_tops;
    int m_selected;
    /// Index of the letter under the finger, else -1
    int m_letter;
};
