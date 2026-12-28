#include "effects/visibleeffectslist.h"

#include <QDomDocument>

#include "effects/backends/builtin/rx3fx.h"
#include "effects/backends/effectmanifest.h"
#include "effects/backends/effectsbackend.h"
#include "effects/backends/effectsbackendmanager.h"
#include "effects/presets/effectxmlelements.h"
#include "moc_visibleeffectslist.cpp"
#include "util/xml.h"

void VisibleEffectsList::setList(const QList<EffectManifestPointer>& newList) {
    m_list = newList;
    emit visibleEffectsListChanged();
}

int VisibleEffectsList::indexOf(EffectManifestPointer pManifest) const {
    return m_list.indexOf(pManifest);
}

const EffectManifestPointer VisibleEffectsList::at(int index) const {
    VERIFY_OR_DEBUG_ASSERT(index >= 0) {
        index = 0;
    }
    VERIFY_OR_DEBUG_ASSERT(index < m_list.size()) {
        index = m_list.size() - 1;
    }
    return m_list.at(index);
}

const EffectManifestPointer VisibleEffectsList::next(const EffectManifestPointer pManifest) const {
    int index = m_list.indexOf(pManifest);
    index++;
    if (index == m_list.size()) {
        index = 0;
    }
    return m_list.at(index);
}

const EffectManifestPointer VisibleEffectsList::previous(
        const EffectManifestPointer pManifest) const {
    int index = m_list.indexOf(pManifest);
    index--;
    if (index < 0) {
        index = m_list.size() - 1;
    }
    return m_list.at(index);
}

void VisibleEffectsList::load(
        EffectsBackendManagerPointer pBackendManager) {
    // The Beat FX of the RX3 skin, in the order of its selector. There is no
    // screen to change the list, so the file has no say in it.
    QList<EffectManifestPointer> visibleEffects;
    const auto ids = rx3fx::beatFxIds();
    for (const auto& id : ids) {
        const auto pManifest = pBackendManager->getManifest(id, EffectBackendType::BuiltIn);
        if (pManifest) {
            visibleEffects.append(pManifest);
        }
    }
    setList(visibleEffects);
}

void VisibleEffectsList::saveEffectsXml(QDomDocument* pDoc) {
    saveEffectsListXml(pDoc, m_list, EffectXml::kVisibleEffects);
    // Going back to a version before 0.12.2: it does not know the effects in
    // our list, and shows those that the file does not call hidden. With all of
    // the others in the list of hidden ones it would have none, and crash.
    saveEffectsListXml(pDoc, {}, EffectXml::kHiddenEffects);
}

void VisibleEffectsList::saveEffectsListXml(QDomDocument* pDoc,
        const QList<EffectManifestPointer>& list,
        const QString& xmlElementName) {
    QDomElement root = pDoc->documentElement();
    QDomElement visibleEffectsElement = pDoc->createElement(xmlElementName);
    root.appendChild(visibleEffectsElement);
    for (const auto& pManifest : std::as_const(list)) {
        VERIFY_OR_DEBUG_ASSERT(pManifest) {
            continue;
        }
        QDomElement effectElement = pDoc->createElement(EffectXml::kEffect);
        visibleEffectsElement.appendChild(effectElement);
        XmlParse::addElement(*pDoc, effectElement, EffectXml::kEffectId, pManifest->id());
        XmlParse::addElement(*pDoc,
                effectElement,
                EffectXml::kEffectBackendType,
                EffectsBackend::backendTypeToString(pManifest->backendType()));
    }
}
