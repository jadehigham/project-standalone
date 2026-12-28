#pragma once

#include <QColor>
#include <QFutureWatcher>
#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVariant>
#include <memory>

#include "library/rekordbox/rekordboxfeature.h"

class BrowseFeature;
class ControlObject;
class ControlProxy;
class SetlogFeature;
class TreeItem;

/// The BROWSE page of the RX3 skin: categories (artist, key, playlist, ...) of
/// one USB drive, the lists inside them, and the tracks at the end of them. This
/// is the state behind the widgets in wrx3browse.h; the tracks themselves are
/// shown by the ordinary track table.
///
/// `[Library],browse_pane` says what the page shows, see Pane.
class Rx3Browser : public QObject {
    Q_OBJECT
  public:
    enum class Category {
        Track,
        Artist,
        Album,
        Genre,
        Key,
        Bpm,
        Playlist,
        History,
        Folder,
        Label,
        Remixer,
        Rating,
        Color,
        Year,
        DateAdded,
        Count,
    };

    enum class Pane {
        Tracks = 0,
        List = 1,
    };

    struct Entry {
        enum class Kind {
            Heading,
            /// Leads to another list
            List,
            /// Leads to tracks
            Tracks,
            /// Nothing behind it
            Empty,
        };
        Kind kind = Kind::List;
        QString text;
        /// Second text of a key: the keys that work with it
        QString detail;
        /// Name of the key in the box in front, if any
        QString key;
        bool keyMatches = false;
        QColor color;
        /// Number of tracks, -1 if unknown
        int count = -1;
        RekordboxFeature::BrowseCondition condition;
        /// Payload of the sidebar item (playlists, history)
        QVariant item;
    };

    Rx3Browser(QObject* pParent,
            RekordboxFeature* pRekordbox,
            SetlogFeature* pHistory,
            BrowseFeature* pFiles);
    ~Rx3Browser() override;

    static QString categoryName(Category category);

    /// Shows what is plugged in. Called when the skin is ready.
    void start();
    /// Shows all tracks of a drive with a rekordbox library.
    bool openDrive(const QString& mountPoint);
    /// Shows the folders of a drive without one.
    void openFiles(const QString& mountPoint);
    /// Changes the drive and stays in the category.
    void switchDrive(const QString& mountPoint);
    void openCategory(Category category);
    void enter(int entry);
    /// One level up. False at the top.
    bool back();
    bool canGoBack() const;
    /// What is on the drive is not known yet.
    bool isReading() const {
        return m_reading;
    }

    /// The skin has a BROWSE page made of this.
    bool isActive() const {
        return m_active;
    }
    void setActive() {
        m_active = true;
    }
    /// The drive in use has no rekordbox library.
    bool hasFilesOnly() const;

    Category category() const {
        return m_category;
    }
    Pane pane() const;
    const QString& mountPoint() const {
        return m_mountPoint;
    }
    QString title() const;
    const QList<Entry>& entries() const {
        return m_entries;
    }
    /// True if the entries are in alphabetical order.
    bool isAlphabetical() const;

    /// Entry to come back to, -1 for the start of a new list.
    int returnEntry() const {
        return m_returnEntry;
    }

  signals:
    /// Another place, or another drive
    void placeChanged();
    /// The entries of the same place are new
    void entriesChanged();
    void driveOpened(const QString& name);

  public slots:
    void slotMountEjected(const QString& mountPoint);

  private slots:
    void slotSidebarVisible(double value);
    void slotKeyboardVisible(double value);
    void slotReferenceKeyChanged();
    void slotDrivesChanged();
    void slotTreeChanged();
    void slotFilesRead();

  private:
    /// A list that was entered
    struct Step {
        QString title;
        RekordboxFeature::BrowseCondition condition;
        QVariant item;
        /// Where in the list before it
        int entry;
    };

    /// Lists one after the other until the tracks
    /// What is in a folder of a drive without a rekordbox library
    struct Files {
        QString folder;
        QStringList folders;
        int tracks = 0;
    };

    static Files readFiles(const QString& folder);
    /// Lists the folder, or shows its tracks if there is nothing else in it.
    void showFiles();
    /// With a slash at the end
    QString currentFolder() const;
    static QList<RekordboxFeature::BrowseField> fields(Category category);
    QList<RekordboxFeature::BrowseCondition> conditions() const;
    void showList();
    void showTracks();
    void setPane(Pane pane);
    void rebuildEntries();
    void addGroups(RekordboxFeature::BrowseField field);
    void addKeys();
    void addFolders();
    void addTree();
    const TreeItem* currentTreeItem() const;

    RekordboxFeature* m_pRekordbox;
    SetlogFeature* m_pHistory;
    BrowseFeature* m_pFiles;
    QFutureWatcher<Files> m_filesWatcher;
    std::unique_ptr<ControlObject> m_pPane;
    /// Made when the skin has made the controls
    std::unique_ptr<ControlProxy> m_pSidebarVisible;
    std::unique_ptr<ControlProxy> m_pKeyboardVisible;
    QTimer m_treeChanged;

    QString m_mountPoint;
    Category m_category;
    QList<Step> m_path;
    QList<Entry> m_entries;
    int m_returnEntry;
    bool m_active;
    bool m_changingPane;
    bool m_reading;
    /// Folders are shown, not the library of the drive.
    bool m_showsFiles;
};
