#include "util/mappedfileguard.h"

#include <QtGlobal>

#ifdef Q_OS_UNIX
#include <signal.h>
#include <sys/mman.h>
#include <unistd.h>

#include <array>
#include <atomic>
#include <cerrno>
#include <cstdint>
#include <mutex>

#include "util/logger.h"
#endif

namespace mixxx {

#ifdef Q_OS_UNIX

namespace {

const Logger kLogger("MappedFileGuard");

// The signal handler can't take a lock or follow pointers that another thread
// may free, so the ranges are in a fixed table.
struct Slot {
    std::atomic<bool> used{false};
    std::atomic<bool> failed{false};
    std::atomic<std::uintptr_t> begin{0};
    /// 0 while the slot is not in effect
    std::atomic<std::uintptr_t> end{0};
};
static_assert(std::atomic<std::uintptr_t>::is_always_lock_free);

// Decks, samplers, preview deck and analyzers: a few dozen at most.
constexpr int kNumSlots = 256;
std::array<Slot, kNumSlots> s_slots;

struct sigaction s_previousAction;
std::uintptr_t s_pageSize = 0;

void onSigBus(int signal, siginfo_t* pInfo, void* pContext) {
    Q_UNUSED(pContext);
    const int savedErrno = errno;
    // si_code <= 0: sent by a process, si_addr means nothing
    if (pInfo->si_code > 0) {
        const auto address = reinterpret_cast<std::uintptr_t>(pInfo->si_addr);
        for (Slot& slot : s_slots) {
            const auto end = slot.end.load();
            const auto begin = slot.begin.load();
            if (address < begin || address >= end || slot.end.load() != end) {
                continue;
            }
            // Up to the end, because on a drive that is gone each further page
            // would fail too, perhaps only after a timeout.
            const auto page = address & ~(s_pageSize - 1);
            if (mmap(reinterpret_cast<void*>(page),
                        end - page,
                        PROT_READ,
                        MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED,
                        -1,
                        0) == MAP_FAILED) {
                break;
            }
            slot.failed.store(true);
            errno = savedErrno;
            return;
        }
    }
    // Not ours. The access is repeated on return and then does what it would
    // have done without this handler.
    sigaction(SIGBUS, &s_previousAction, nullptr);
    if (pInfo->si_code <= 0) {
        raise(signal);
    }
    errno = savedErrno;
}

void installHandler() {
    s_pageSize = static_cast<std::uintptr_t>(sysconf(_SC_PAGESIZE));
    struct sigaction action {};
    action.sa_sigaction = onSigBus;
    action.sa_flags = SA_SIGINFO | SA_RESTART;
    sigemptyset(&action.sa_mask);
    if (sigaction(SIGBUS, &action, &s_previousAction) != 0) {
        kLogger.warning() << "Can't handle SIGBUS, errno" << errno;
    }
}

} // namespace

MappedFileGuard::MappedFileGuard(const void* pData, std::size_t size)
        : m_slot(-1) {
    if (!pData || size == 0) {
        return;
    }
    static std::once_flag s_installed;
    std::call_once(s_installed, installHandler);
    for (int i = 0; i < kNumSlots; ++i) {
        Slot& slot = s_slots[i];
        bool expected = false;
        if (!slot.used.compare_exchange_strong(expected, true)) {
            continue;
        }
        const auto begin = reinterpret_cast<std::uintptr_t>(pData);
        slot.failed.store(false);
        slot.begin.store(begin);
        slot.end.store(begin + size);
        m_slot = i;
        return;
    }
    kLogger.warning() << "Too many mapped files, this one is not guarded";
}

MappedFileGuard::~MappedFileGuard() {
    if (m_slot < 0) {
        return;
    }
    Slot& slot = s_slots[m_slot];
    slot.end.store(0);
    slot.begin.store(0);
    slot.used.store(false);
}

bool MappedFileGuard::failed() const {
    return m_slot >= 0 && s_slots[m_slot].failed.load();
}

#else

MappedFileGuard::MappedFileGuard(const void* pData, std::size_t size)
        : m_slot(-1) {
    Q_UNUSED(pData);
    Q_UNUSED(size);
}

MappedFileGuard::~MappedFileGuard() = default;

bool MappedFileGuard::failed() const {
    return false;
}

#endif

} // namespace mixxx
