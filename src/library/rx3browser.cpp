#include "library/rx3browser.h"

#include <QCollator>
#include <QDir>
#include <QDirIterator>
#include <QHash>
#include <QLocale>
#include <QtConcurrent>
#include <algorithm>

#include "control/controlobject.h"
#include "control/controlproxy.h"
#include "library/browse/browsefeature.h"
#include "library/harmonicmatch.h"
#include "library/trackset/setlogfeature.h"
#include "library/treeitem.h"
#include "library/treeitemmodel.h"
#include "moc_rx3browser.cpp"
#include "preferences/systemsettings.h"
#include "sources/soundsourceproxy.h"
#include "track/keyutils.h"

using mixxx::track::io::key::ChromaticKey;
using Condition = RekordboxFeature::BrowseCondition;
using Field = RekordboxFeature::BrowseField;
using Group = RekordboxFeature::BrowseGroup;

namespace {

QList<ChromaticKey> allKeys() {
    QList<ChromaticKey> keys;
    for (int i = 1; i < mixxx::track::io::key::ChromaticKey_ARRAYSIZE; ++i) {
        keys.append(static_cast<ChromaticKey>(i));
    }
    std::sort(keys.begin(), keys.end(), [](ChromaticKey a, ChromaticKey b) {
        return KeyUtils::keyToCircleOfFifthsOrder(a, KeyUtils::KeyNotation::Lancelot) <
                KeyUtils::keyToCircleOfFifthsOrder(b, KeyUtils::KeyNotation::Lancelot);
    });
    return keys;
}

/// The keys that work with `key`, itself first.
QList<ChromaticKey> matchingKeys(ChromaticKey key) {
    const int range = HarmonicMatch::instance().matchingRange();
    QList<ChromaticKey> keys{key};
    const QList<ChromaticKey> candidates = allKeys();
    for (const ChromaticKey other : candidates) {
        if (other != key && HarmonicMatch::isCompatible(key, other, range)) {
            keys.append(other);
        }
    }
    return keys;
}

QString keyNames(const QList<ChromaticKey>& keys) {
    QStringList names;
    for (const ChromaticKey key : keys) {
        names.append(KeyUtils::keyToString(key));
    }
    return names.join(QStringLiteral(", "));
}

/// The order of names, "Set 2" before "Set 10"
QCollator nameOrder() {
    // The C locale has no such order.
    QCollator collator{QLocale(QLocale::English)};
    collator.setCaseSensitivity(Qt::CaseInsensitive);
    collator.setNumericMode(true);
    return collator;
}

QString colorName(const QColor& color) {
    // As RekordboxFeature stores them
    static const QHash<QRgb, QString> kNames{
            {qRgb(0xf8, 0x70, 0xf8), QStringLiteral("Pink")},
            {qRgb(0x87, 0x09, 0x00), QStringLiteral("Red")},
            {qRgb(0xf8, 0xa0, 0x30), QStringLiteral("Orange")},
            {qRgb(0xf8, 0xe3, 0x31), QStringLiteral("Yellow")},
            {qRgb(0x1e, 0xe0, 0x00), QStringLiteral("Green")},
            {qRgb(0x16, 0xc0, 0xf8), QStringLiteral("Aqua")},
            {qRgb(0x01, 0x50, 0xf8), QStringLiteral("Blue")},
            {qRgb(0x98, 0x08, 0xf8), QStringLiteral("Purple")}};
    return kNames.value(color.rgb(), color.name());
}

} // namespace

Rx3Browser::Rx3Browser(QObject* pParent,
        RekordboxFeature* pRekordbox,
        SetlogFeature* pHistory,
        BrowseFeature* pFiles)
        : QObject(pParent),
          m_pRekordbox(pRekordbox),
          m_pHistory(pHistory),
          m_pFiles(pFiles),
          m_pPane(std::make_unique<ControlObject>(
                  ConfigKey(QStringLiteral("[Library]"), QStringLiteral("browse_pane")))),
          m_category(Category::Track),
          m_returnEntry(-1),
          m_active(false),
          m_changingPane(false),
          m_reading(false),
          m_showsFiles(false) {
    connect(&m_filesWatcher,
            &QFutureWatcher<Files>::finished,
            this,
            &Rx3Browser::slotFilesRead);
    connect(&HarmonicMatch::instance(),
            &HarmonicMatch::referenceKeyChanged,
            this,
            &Rx3Browser::slotReferenceKeyChanged);
    m_treeChanged.setSingleShot(true);
    m_treeChanged.setInterval(0);
    connect(&m_treeChanged, &QTimer::timeout, this, &Rx3Browser::slotTreeChanged);
    if (m_pHistory) {
        const TreeItemModel* pModel = m_pHistory->sidebarModel();
        const auto restart = [this] { m_treeChanged.start(); };
        connect(pModel, &QAbstractItemModel::rowsInserted, this, restart);
        connect(pModel, &QAbstractItemModel::rowsRemoved, this, restart);
        connect(pModel, &QAbstractItemModel::modelReset, this, restart);
        connect(pModel, &QAbstractItemModel::dataChanged, this, restart);
    }
}

Rx3Browser::~Rx3Browser() = default;

// static
QString Rx3Browser::categoryName(Category category) {
    switch (category) {
    case Category::Track:
        return tr("TRACK");
    case Category::Artist:
        return tr("ARTIST");
    case Category::Album:
        return tr("ALBUM");
    case Category::Genre:
        return tr("GENRE");
    case Category::Key:
        return tr("KEY");
    case Category::Bpm:
        return tr("BPM");
    case Category::Playlist:
        return tr("PLAYLIST");
    case Category::History:
        return tr("HISTORY");
    case Category::Folder:
        return tr("FOLDER");
    case Category::Label:
        return tr("LABEL");
    case Category::Remixer:
        return tr("REMIXER");
    case Category::Rating:
        return tr("RATING");
    case Category::Color:
        return tr("COLOR");
    case Category::Year:
        return tr("YEAR");
    case Category::DateAdded:
        return tr("DATE ADDED");
    case Category::Count:
        break;
    }
    return QString();
}

// static
QList<Field> Rx3Browser::fields(Category category) {
    switch (category) {
    case Category::Artist:
        return {Field::Artist, Field::Album};
    case Category::Album:
        return {Field::Album};
    case Category::Genre:
        return {Field::Genre, Field::Artist, Field::Album};
    case Category::Label:
        return {Field::Label, Field::Artist, Field::Album};
    case Category::Remixer:
        return {Field::Remixer, Field::Album};
    case Category::Bpm:
        return {Field::Bpm};
    case Category::Rating:
        return {Field::Rating};
    case Category::Color:
        return {Field::Color};
    case Category::Year:
        return {Field::Year};
    case Category::DateAdded:
        return {Field::DateAdded};
    default:
        return {};
    }
}

Rx3Browser::Pane Rx3Browser::pane() const {
    return static_cast<Pane>(static_cast<int>(m_pPane->get()));
}

void Rx3Browser::setPane(Pane pane) {
    // The top bar lights PLAYLIST while [Sidebar],sidebar_visible is on.
    m_changingPane = true;
    if (m_pSidebarVisible) {
        m_pSidebarVisible->set(
                pane == Pane::List && m_category == Category::Playlist ? 1.0 : 0.0);
    }
    m_pPane->set(static_cast<double>(pane));
    m_changingPane = false;
}

void Rx3Browser::start() {
    if (!m_active) {
        return;
    }
    // The skin has made its controls by now.
    m_pSidebarVisible = std::make_unique<ControlProxy>(
            QStringLiteral("[Sidebar]"), QStringLiteral("sidebar_visible"));
    m_pSidebarVisible->connectValueChanged(this, &Rx3Browser::slotSidebarVisible);
    m_pKeyboardVisible = std::make_unique<ControlProxy>(
            QStringLiteral("[Skin]"), QStringLiteral("show_keyboard"));
    m_pKeyboardVisible->connectValueChanged(this, &Rx3Browser::slotKeyboardVisible);
    if (SystemSettings* pSettings = SystemSettings::tryInstance()) {
        connect(pSettings,
                &SystemSettings::driveInfoChanged,
                this,
                &Rx3Browser::slotDrivesChanged,
                Qt::UniqueConnection);
        connect(pSettings,
                &SystemSettings::usbRowsChanged,
                this,
                &Rx3Browser::slotDrivesChanged,
                Qt::UniqueConnection);
    }
    if (!openDrive(m_mountPoint) && !openDrive(QString())) {
        m_mountPoint.clear();
        m_category = Category::Track;
        showList();
        slotDrivesChanged();
    }
}

bool Rx3Browser::openDrive(const QString& mountPoint) {
    if (!m_pRekordbox) {
        return false;
    }
    const QString found = m_pRekordbox->browsableDevice(mountPoint);
    if (found.isEmpty()) {
        return false;
    }
    m_mountPoint = found;
    openCategory(Category::Track);
    emit driveOpened(QDir(found).dirName());
    return true;
}

void Rx3Browser::openFiles(const QString& mountPoint) {
    m_mountPoint = mountPoint;
    m_path.clear();
    m_category = Category::Folder;
    m_returnEntry = -1;
    m_showsFiles = true;
    showFiles();
    emit driveOpened(QDir(mountPoint).dirName());
}

QString Rx3Browser::currentFolder() const {
    return m_path.isEmpty() ? m_mountPoint + QLatin1Char('/')
                            : m_path.last().condition.values.value(0).toString();
}

// static
Rx3Browser::Files Rx3Browser::readFiles(const QString& folder) {
    Files files;
    files.folder = folder;
    QDirIterator it(folder, QDir::AllDirs | QDir::Files | QDir::NoDotAndDotDot);
    while (it.hasNext()) {
        it.next();
        const QFileInfo info = it.fileInfo();
        if (info.isDir()) {
            // Not the DJ's
            if (info.fileName() != QStringLiteral("System Volume Information") &&
                    info.fileName() != QStringLiteral("lost+found") &&
                    !info.fileName().startsWith(QLatin1Char('$'))) {
                files.folders.append(info.fileName());
            }
        } else if (SoundSourceProxy::isFileNameSupported(info.fileName())) {
            ++files.tracks;
        }
    }
    const QCollator collator = nameOrder();
    std::sort(files.folders.begin(), files.folders.end(), collator);
    return files;
}

void Rx3Browser::showFiles() {
    m_reading = true;
    SystemSettings* pSettings = SystemSettings::tryInstance();
    const int count = pSettings ? pSettings->usbRowLabels().size() : 0;
    bool hasLibrary = false;
    for (int i = 0; i < count; ++i) {
        const SystemSettings::DriveInfo info = pSettings->driveInfo(i);
        hasLibrary |= info.mountPoint == m_mountPoint && info.hasRekordbox;
    }
    if (!hasLibrary) {
        // Not on this thread: the drive may take seconds to answer.
        m_filesWatcher.setFuture(QtConcurrent::run(&Rx3Browser::readFiles, currentFolder()));
    }
    showList();
}

void Rx3Browser::slotFilesRead() {
    const Files files = m_filesWatcher.result();
    if (!m_reading || !hasFilesOnly() || files.folder != currentFolder()) {
        return;
    }
    m_reading = false;
    if (files.tracks > 0 && files.folders.isEmpty()) {
        showTracks();
        return;
    }
    if (files.tracks > 0) {
        Entry entry;
        entry.kind = Entry::Kind::Tracks;
        entry.text = tr("Tracks in this folder");
        entry.count = files.tracks;
        entry.condition = Condition{Field::InFolder, {files.folder}};
        m_entries.append(entry);
    }
    for (const QString& folder : files.folders) {
        Entry entry;
        entry.kind = Entry::Kind::List;
        entry.text = folder;
        entry.condition = Condition{Field::BelowFolder,
                {QString(files.folder + folder + QLatin1Char('/'))}};
        m_entries.append(entry);
    }
    emit placeChanged();
}

bool Rx3Browser::hasFilesOnly() const {
    return !m_mountPoint.isEmpty() &&
            (!m_pRekordbox || m_pRekordbox->browsableDevice(m_mountPoint).isEmpty());
}

void Rx3Browser::switchDrive(const QString& mountPoint) {
    if (!m_pRekordbox || m_pRekordbox->browsableDevice(mountPoint).isEmpty()) {
        openFiles(mountPoint);
        return;
    }
    const Category category = hasFilesOnly() ? Category::Track : m_category;
    m_mountPoint = m_pRekordbox->browsableDevice(mountPoint);
    openCategory(category);
    emit driveOpened(QDir(m_mountPoint).dirName());
}

void Rx3Browser::openCategory(Category category) {
    if (hasFilesOnly()) {
        openFiles(m_mountPoint);
        return;
    }
    m_category = category;
    m_path.clear();
    m_returnEntry = -1;
    m_reading = false;
    m_showsFiles = false;
    if (category == Category::Track && !m_mountPoint.isEmpty()) {
        showTracks();
    } else {
        showList();
    }
}

QList<Condition> Rx3Browser::conditions() const {
    QList<Condition> conditions;
    if (m_category == Category::Folder) {
        // A folder is inside the one before it.
        if (!m_path.isEmpty()) {
            conditions.append(m_path.last().condition);
        }
        return conditions;
    }
    for (const Step& step : m_path) {
        if (step.condition.field != Field::None) {
            conditions.append(step.condition);
        }
    }
    return conditions;
}

void Rx3Browser::showList() {
    rebuildEntries();
    setPane(Pane::List);
    emit placeChanged();
}

void Rx3Browser::showTracks() {
    if (hasFilesOnly()) {
        m_pFiles->showFolder(currentFolder());
    } else {
        m_pRekordbox->showBrowsedTracks(m_mountPoint, conditions());
    }
    setPane(Pane::Tracks);
    emit placeChanged();
}

void Rx3Browser::enter(int entry) {
    if (entry < 0 || entry >= m_entries.size()) {
        return;
    }
    const Entry chosen = m_entries.at(entry);
    if (chosen.kind == Entry::Kind::Heading || chosen.kind == Entry::Kind::Empty) {
        return;
    }
    m_path.append(Step{chosen.text, chosen.condition, chosen.item, entry});
    m_returnEntry = -1;
    if (chosen.kind == Entry::Kind::List) {
        if (hasFilesOnly()) {
            showFiles();
        } else {
            showList();
        }
        return;
    }
    if (chosen.item.isValid()) {
        LibraryFeature* pFeature = m_pRekordbox;
        if (m_category == Category::History) {
            pFeature = m_pHistory;
        }
        const TreeItem* pItem = currentTreeItem();
        if (!pItem) {
            // Gone in the meantime
            m_path.removeLast();
            showList();
            return;
        }
        TreeItemModel* pModel = pFeature->sidebarModel();
        const QModelIndexList found = pModel->match(pModel->index(0, 0),
                TreeItemModel::kDataRole,
                chosen.item,
                1,
                Qt::MatchExactly | Qt::MatchRecursive);
        if (!found.isEmpty()) {
            pFeature->activateChild(found.first());
        }
        setPane(Pane::Tracks);
        emit placeChanged();
        return;
    }
    showTracks();
}

bool Rx3Browser::canGoBack() const {
    return !m_path.isEmpty();
}

bool Rx3Browser::back() {
    if (!canGoBack()) {
        return false;
    }
    m_returnEntry = m_path.takeLast().entry;
    if (hasFilesOnly()) {
        showFiles();
    } else {
        showList();
    }
    return true;
}

QString Rx3Browser::title() const {
    if (m_mountPoint.isEmpty()) {
        return QString();
    }
    if (m_category == Category::Track) {
        return tr("ALL TRACKS");
    }
    QStringList parts{categoryName(m_category)};
    for (const Step& step : m_path) {
        parts.append(step.title);
    }
    if (parts.size() > 2) {
        // The level before the last one says enough.
        parts = parts.mid(parts.size() - 2);
    }
    return parts.join(QStringLiteral("  \u203A  "));
}

bool Rx3Browser::isAlphabetical() const {
    if (m_category == Category::Folder) {
        return true;
    }
    switch (fields(m_category).value(m_path.size(), Field::None)) {
    case Field::Artist:
    case Field::Album:
    case Field::Genre:
    case Field::Label:
    case Field::Remixer:
        return true;
    default:
        return false;
    }
}

void Rx3Browser::rebuildEntries() {
    m_entries.clear();
    // Files come from slotFilesRead().
    if (m_mountPoint.isEmpty() || hasFilesOnly()) {
        return;
    }
    switch (m_category) {
    case Category::Track:
        break;
    case Category::Key:
        addKeys();
        break;
    case Category::Playlist:
    case Category::History:
        addTree();
        break;
    case Category::Folder:
        addFolders();
        break;
    default:
        addGroups(fields(m_category).value(m_path.size(), Field::None));
        break;
    }
}

void Rx3Browser::addGroups(Field field) {
    QList<Group> groups = m_pRekordbox->browseGroups(m_mountPoint, field, conditions());
    const bool last = m_path.size() + 1 >= fields(m_category).size();
    int total = 0;
    QList<QPair<QCollatorSortKey, Entry>> named;
    const QCollator collator = nameOrder();
    QList<Entry> unnamed;
    for (const Group& group : std::as_const(groups)) {
        total += group.count;
        Entry entry;
        entry.kind = last ? Entry::Kind::Tracks : Entry::Kind::List;
        entry.count = group.count;
        entry.condition = Condition{field, {group.value}};
        const QString value = group.value.toString();
        bool known = !value.isEmpty();
        entry.text = value;
        switch (field) {
        case Field::Bpm:
        case Field::Year:
            known = group.value.toInt() > 0;
            break;
        case Field::Rating: {
            const int stars = group.value.toInt();
            known = stars > 0;
            entry.text = QString(stars, QChar(0x2605)) +
                    QString(qMax(0, 5 - stars), QChar(0x2606));
            break;
        }
        case Field::Color:
            known = group.value.toInt() > 0;
            entry.color = QColor::fromRgb(QRgb(group.value.toUInt()) & 0xffffff);
            entry.text = colorName(entry.color);
            break;
        default:
            break;
        }
        if (known) {
            named.append({collator.sortKey(entry.text), entry});
        } else {
            entry.color = QColor();
            entry.text = field == Field::Rating ? tr("Not rated")
                    : field == Field::Color     ? tr("No color")
                                                : tr("Unknown");
            unnamed.append(entry);
        }
    }
    const bool newestFirst =
            field == Field::Year || field == Field::DateAdded || field == Field::Rating;
    std::sort(named.begin(), named.end(), [newestFirst](const auto& a, const auto& b) {
        return newestFirst ? b.first < a.first : a.first < b.first;
    });
    if (!m_path.isEmpty() && !groups.isEmpty()) {
        Entry all;
        all.kind = Entry::Kind::Tracks;
        all.text = tr("All tracks");
        all.count = total;
        m_entries.append(all);
    }
    for (const auto& entry : std::as_const(named)) {
        m_entries.append(entry.second);
    }
    m_entries.append(unnamed);
}

void Rx3Browser::addKeys() {
    struct KeyTracks {
        QVariantList texts;
        int count = 0;
    };
    QHash<ChromaticKey, KeyTracks> tracks;
    const QList<Group> groups = m_pRekordbox->browseGroups(m_mountPoint, Field::Key, {});
    for (const Group& group : groups) {
        // The same key can be written in several ways.
        KeyTracks& key = tracks[KeyUtils::guessKeyFromText(group.value.toString())];
        key.texts.append(group.value);
        key.count += group.count;
    }
    const auto keyEntry = [&tracks](ChromaticKey key, bool matches) {
        const KeyTracks& found = tracks.value(key);
        Entry entry;
        entry.kind = found.count > 0 ? Entry::Kind::Tracks : Entry::Kind::Empty;
        entry.key = KeyUtils::keyToString(key);
        entry.text = entry.key;
        entry.keyMatches = matches;
        entry.detail = keyNames(matchingKeys(key));
        entry.count = found.count;
        entry.condition = Condition{Field::Key, found.texts};
        return entry;
    };
    const auto addHeading = [this](const QString& text) {
        Entry heading;
        heading.kind = Entry::Kind::Heading;
        heading.text = text;
        m_entries.append(heading);
    };

    const HarmonicMatch& match = HarmonicMatch::instance();
    const ChromaticKey reference = match.referenceKey();
    QList<ChromaticKey> matching;
    if (reference == mixxx::track::io::key::INVALID) {
        addHeading(tr("Load a track to see the keys that match it"));
    } else {
        matching = matchingKeys(reference);
        addHeading(tr("MATCH %1 ON DECK %2")
                        .arg(KeyUtils::keyToString(reference))
                        .arg(match.referenceDeckNumber()));
        Entry all;
        all.key = tr("ALL");
        all.text = tr("Match %1").arg(KeyUtils::keyToString(reference));
        all.keyMatches = true;
        all.detail = tr("Every matching key: %1").arg(keyNames(matching));
        all.condition.field = Field::Key;
        all.count = 0;
        for (const ChromaticKey key : std::as_const(matching)) {
            all.count += tracks.value(key).count;
            all.condition.values += tracks.value(key).texts;
        }
        all.kind = all.count > 0 ? Entry::Kind::Tracks : Entry::Kind::Empty;
        m_entries.append(all);
        for (const ChromaticKey key : std::as_const(matching)) {
            m_entries.append(keyEntry(key, true));
        }
        addHeading(tr("OTHER KEYS"));
    }
    const QList<ChromaticKey> keys = allKeys();
    for (const ChromaticKey key : keys) {
        if (!matching.contains(key) && tracks.contains(key)) {
            m_entries.append(keyEntry(key, false));
        }
    }
    const KeyTracks unknown = tracks.value(mixxx::track::io::key::INVALID);
    if (unknown.count > 0) {
        Entry entry;
        entry.kind = Entry::Kind::Tracks;
        entry.key = QStringLiteral("-");
        entry.text = tr("Unknown");
        entry.detail = tr("No key");
        entry.count = unknown.count;
        entry.condition = Condition{Field::Key, unknown.texts};
        m_entries.append(entry);
    }
}

void Rx3Browser::addFolders() {
    const QStringList locations = m_pRekordbox->browseLocations(m_mountPoint);
    // With the slash at the end
    QString folder;
    if (m_path.isEmpty()) {
        folder = m_mountPoint + QLatin1Char('/');
        // Where rekordbox puts every track it exports; a list with only that
        // folder would be one tap more.
        const QString contents = folder + QStringLiteral("Contents/");
        if (std::all_of(locations.cbegin(), locations.cend(), [&](const QString& location) {
                return location.startsWith(contents);
            })) {
            folder = contents;
        }
    } else {
        folder = m_path.last().condition.values.value(0).toString();
    }
    QMap<QString, int> below;
    QHash<QString, bool> hasFolders;
    int here = 0;
    for (const QString& location : locations) {
        if (!location.startsWith(folder)) {
            continue;
        }
        const auto end = location.indexOf(QLatin1Char('/'), folder.size());
        if (end < 0) {
            ++here;
            continue;
        }
        const QString name = location.mid(folder.size(), end - folder.size());
        ++below[name];
        if (location.indexOf(QLatin1Char('/'), end + 1) >= 0) {
            hasFolders.insert(name, true);
        }
    }
    if (here > 0) {
        Entry entry;
        entry.kind = Entry::Kind::Tracks;
        entry.text = tr("Tracks in this folder");
        entry.count = here;
        entry.condition = Condition{Field::InFolder, {folder}};
        m_entries.append(entry);
    }
    QStringList names = below.keys();
    const QCollator collator = nameOrder();
    std::sort(names.begin(), names.end(), collator);
    for (const QString& name : std::as_const(names)) {
        Entry entry;
        const bool more = hasFolders.value(name);
        entry.kind = more ? Entry::Kind::List : Entry::Kind::Tracks;
        entry.text = name;
        entry.count = below.value(name);
        entry.condition = Condition{Field::BelowFolder, {QString(folder + name + QLatin1Char('/'))}};
        m_entries.append(entry);
    }
}

const TreeItem* Rx3Browser::currentTreeItem() const {
    const TreeItem* pItem = nullptr;
    if (m_category == Category::History) {
        pItem = m_pHistory ? m_pHistory->volumeItem(m_mountPoint) : nullptr;
    } else {
        pItem = m_pRekordbox ? m_pRekordbox->deviceItem(m_mountPoint) : nullptr;
    }
    for (const Step& step : m_path) {
        if (!pItem) {
            return nullptr;
        }
        const QList<TreeItem*> children = pItem->children();
        const auto it = std::find_if(
                children.cbegin(), children.cend(), [&step](const TreeItem* pChild) {
                    return pChild->getData() == step.item;
                });
        pItem = it == children.cend() ? nullptr : *it;
    }
    return pItem;
}

void Rx3Browser::addTree() {
    const TreeItem* pItem = currentTreeItem();
    if (!pItem) {
        return;
    }
    const QList<TreeItem*> children = pItem->children();
    for (const TreeItem* pChild : children) {
        // The first one below a drive is "All Tracks": the TRACK category.
        if (m_category == Category::Playlist && m_path.isEmpty() &&
                pChild->getData().toList().value(0).toString() == m_mountPoint) {
            continue;
        }
        Entry entry;
        entry.kind = pChild->hasChildren() ? Entry::Kind::List : Entry::Kind::Tracks;
        entry.text = pChild->getLabel();
        entry.item = pChild->getData();
        m_entries.append(entry);
    }
}

void Rx3Browser::slotTreeChanged() {
    if (m_category == Category::History && pane() == Pane::List) {
        rebuildEntries();
        emit entriesChanged();
    }
}

void Rx3Browser::slotReferenceKeyChanged() {
    if (m_category == Category::Key && pane() == Pane::List) {
        rebuildEntries();
        emit entriesChanged();
    }
}

void Rx3Browser::slotSidebarVisible(double value) {
    if (m_changingPane) {
        return;
    }
    if (value > 0.0) {
        openCategory(Category::Playlist);
        return;
    }
    if (pane() == Pane::List && m_category == Category::Playlist) {
        openCategory(Category::Track);
    }
}

void Rx3Browser::slotKeyboardVisible(double value) {
    // The search looks through the whole drive.
    if (value > 0.0 && !m_mountPoint.isEmpty() && !hasFilesOnly() &&
            m_category != Category::Track) {
        openCategory(Category::Track);
    }
}

void Rx3Browser::slotDrivesChanged() {
    if (!m_mountPoint.isEmpty()) {
        if (m_showsFiles && !hasFilesOnly()) {
            // Its library has been read by now.
            openDrive(m_mountPoint);
        }
        return;
    }
    if (openDrive(QString())) {
        return;
    }
    // Drives with a rekordbox library come once it has been read.
    SystemSettings* pSettings = SystemSettings::tryInstance();
    const int count = pSettings ? pSettings->usbRowLabels().size() : 0;
    QString filesOnly;
    for (int i = 0; i < count; ++i) {
        const SystemSettings::DriveInfo info = pSettings->driveInfo(i);
        if (info.hasRekordbox) {
            return;
        }
        if (filesOnly.isEmpty()) {
            filesOnly = info.mountPoint;
        }
    }
    if (!filesOnly.isEmpty()) {
        openFiles(filesOnly);
    }
}

void Rx3Browser::slotMountEjected(const QString& mountPoint) {
    if (QDir::cleanPath(mountPoint) != QDir::cleanPath(m_mountPoint)) {
        return;
    }
    m_mountPoint.clear();
    if (openDrive(QString())) {
        return;
    }
    m_path.clear();
    m_category = Category::Track;
    m_returnEntry = -1;
    m_reading = false;
    m_showsFiles = false;
    showList();
    emit driveOpened(QString());
    // The settings may still know the ejected drive.
    QTimer::singleShot(0, this, &Rx3Browser::slotDrivesChanged);
}
