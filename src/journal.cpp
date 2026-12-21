#include "journal.h"

#include "json.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <optional>
#include <set>

namespace {

const char *const kStatuses[] = {"pending", "confirmed", "auto",
                                 "skipped", "missed", "made-up"};

bool validStatus(const std::string &status) {
    for (const char *known : kStatuses) {
        if (status == known) return true;
    }
    return false;
}

std::string csvQuote(const std::string &value) {
    std::string escaped;
    escaped.reserve(value.size() + 2);
    escaped.push_back('"');
    for (char c : value) {
        if (c == '"') escaped.push_back('"');
        escaped.push_back(c);
    }
    escaped.push_back('"');
    return escaped;
}

std::string lowerUtf8(const std::string &text) {
    std::string out;
    out.reserve(text.size());
    for (size_t i = 0; i < text.size();) {
        const unsigned char c = static_cast<unsigned char>(text[i]);
        if (c < 0x80) {
            out.push_back(static_cast<char>(std::tolower(c)));
            ++i;
            continue;
        }
        if (c == 0xD0 && i + 1 < text.size()) {
            const unsigned char d = static_cast<unsigned char>(text[i + 1]);
            if (d >= 0x90 && d <= 0x9F) {  // А..П -> а..п
                out.push_back(static_cast<char>(0xD0));
                out.push_back(static_cast<char>(d + 0x20));
                i += 2;
                continue;
            }
            if (d >= 0xA0 && d <= 0xAF) {  // Р..Я -> р..я
                out.push_back(static_cast<char>(0xD1));
                out.push_back(static_cast<char>(d - 0x20));
                i += 2;
                continue;
            }
            if (d == 0x81) {  // Ё -> ё
                out.push_back(static_cast<char>(0xD1));
                out.push_back(static_cast<char>(0x91));
                i += 2;
                continue;
            }
        }
        out.push_back(static_cast<char>(c));
        ++i;
    }
    return out;
}

std::vector<std::string> searchTokens(const std::string &query) {
    std::vector<std::string> tokens;
    std::string current;
    for (char c : lowerUtf8(query)) {
        if (std::isspace(static_cast<unsigned char>(c))) {
            if (!current.empty()) {
                tokens.push_back(current);
                current.clear();
            }
        } else {
            current.push_back(c);
        }
    }
    if (!current.empty()) tokens.push_back(current);
    return tokens;
}

std::string prettyDateIso(const std::string &iso) {
    if (iso.size() >= 10) {
        return iso.substr(8, 2) + "." + iso.substr(5, 2) + "."
            + iso.substr(0, 4);
    }
    return iso;
}

}  // namespace

Journal::Journal(AppSettings *settings, SalaatEngine *engine)
    : m_settings(settings), m_engine(engine) {
    m_now = [] { return static_cast<int64_t>(std::time(nullptr)); };
    m_writer = [](const std::wstring &path, const std::string &data) {
        return writeFileAtomicUtf8(path, data);
    };
    m_wasEnabled = settings ? settings->enabled : true;
}

void Journal::setWriterForTests(
    std::function<bool(const std::wstring &, const std::string &)> writer) {
    if (writer) m_writer = std::move(writer);
}

void Journal::setNowProvider(std::function<int64_t()> provider) {
    if (provider) m_now = std::move(provider);
}

int64_t Journal::nowEpoch() const {
    return m_now();
}

std::string Journal::localIso(int64_t epoch) const {
    return isoLocalDateTime(epoch, m_settings->effectiveOffset());
}

bool Journal::tracked(int index) const {
    if (index < 0 || index >= 6) return false;
    if (index == 5) return m_settings->witr;
    return true;
}

int64_t Journal::displayEpoch(const JournalEntry &entry) const {
    if (entry.prayer == "witr" && entry.notify > 0) return entry.notify;
    return entry.start;
}

PrayerDay Journal::windowsFor(const CivilDate &date) const {
    return timesFor(date);
}

PrayerDay Journal::timesFor(const CivilDate &date) const {
    PrayerDay result;
    result.date = date;
    if (!m_engine || !m_engine->loaded()) return result;

    const PrayerTimesDay today = m_engine->calculate(*m_settings, date);
    const CivilDate nextDate = addDays(date, 1);
    const PrayerTimesDay next = m_engine->calculate(*m_settings, nextDate);
    const double offset = m_settings->effectiveOffset();

    // Engine index order: 0 Fajr, 1 Shurooq, 2 Dhuhr, 3 Asr, 4 Maghrib, 5 Isha.
    // Settings adjust[] order: 0 Fajr, 1 Dhuhr, 2 Asr, 3 Maghrib, 4 Isha,
    // 5 Witr.
    double engineAdjust[6] = {
        m_settings->adjust[0],
        0.0,
        m_settings->adjust[1] + m_settings->dhuhrMinutes,
        m_settings->adjust[2],
        m_settings->adjust[3] + m_settings->maghribMinutes,
        m_settings->adjust[4],
    };

    std::optional<int64_t> times[6];
    for (int i = 0; i < 6; ++i) {
        if (!today.valid[i]) continue;
        int64_t base = epochFromCivil(date, today.hour[i], today.minute[i],
                                      today.second[i], offset);
        base += static_cast<int64_t>(std::llround(engineAdjust[i] * 60.0));
        times[i] = base;
    }
    std::optional<int64_t> nextFajr;
    if (next.valid[0]) {
        int64_t base = epochFromCivil(nextDate, next.hour[0], next.minute[0],
                                      next.second[0], offset);
        base += static_cast<int64_t>(std::llround(m_settings->adjust[0] * 60.0));
        nextFajr = base;
    }

    auto setWindow = [&](int index, std::optional<int64_t> start,
                         std::optional<int64_t> deadline) {
        if (!start || !deadline || *deadline <= *start) return;
        result.prayers[index].available = true;
        result.prayers[index].start = *start;
        result.prayers[index].notify = *start;
        result.prayers[index].deadline = *deadline;
    };

    setWindow(0, times[0], times[1]);          // Fajr: Fajr -> Shurooq
    setWindow(1, times[2], times[3]);          // Dhuhr: Dhuhr -> Asr
    setWindow(2, times[3], times[4]);          // Asr: Asr -> Maghrib
    setWindow(3, times[4], times[5]);          // Maghrib: Maghrib -> Ishaa
    setWindow(4, times[5], nextFajr);          // Ishaa: Ishaa -> next Fajr

    // Witr: the last third of the night between Maghrib and next Fajr.
    if (times[4] && nextFajr && *nextFajr > *times[4]) {
        int64_t night = *nextFajr - *times[4];
        int64_t start = *times[4] + (night * 2) / 3;
        start += static_cast<int64_t>(
            std::llround(m_settings->adjust[5] * 60.0));
        if (start < *times[4]) start = *times[4];
        if (*nextFajr > start) {
            result.prayers[5].available = true;
            result.prayers[5].start = start;
            result.prayers[5].notify = start;
            result.prayers[5].deadline = *nextFajr;
        }
    }
    return result;
}

std::vector<JournalEntry> *Journal::dayList(const CivilDate &date) {
    return &m_days[isoDate(date)];
}

JournalEntry *Journal::find(const std::string &id) {
    for (auto &day : m_days) {
        for (JournalEntry &entry : day.second) {
            if (entry.id == id) return &entry;
        }
    }
    return nullptr;
}

const JournalEntry *Journal::find(const std::string &id) const {
    for (const auto &day : m_days) {
        for (const JournalEntry &entry : day.second) {
            if (entry.id == id) return &entry;
        }
    }
    return nullptr;
}

bool Journal::ensureDay(const CivilDate &date, int64_t now) {
    const PrayerDay windows = timesFor(date);
    const std::string dateKey = isoDate(date);
    auto &list = m_days[dateKey];

    bool changed = false;
    for (int index = 0; index < 6; ++index) {
        if (!tracked(index)) continue;
        const PrayerWindow &window = windows.prayers[index];
        if (!window.available) continue;
        const std::string key = prayerKey(index);

        JournalEntry *existing = nullptr;
        for (JournalEntry &entry : list) {
            if (!entry.qada && entry.prayer == key) {
                existing = &entry;
                break;
            }
        }
        if (existing) {
            // Location, time zone, calculation method and adjustments can all
            // change after the day was first scheduled.  Recalculate the
            // window so the journal follows the current settings instead of
            // keeping times computed for the previous city.
            if (existing->start != window.start
                || existing->notify != window.notify
                || existing->deadline != window.deadline) {
                existing->start = window.start;
                existing->notify = window.notify;
                existing->deadline = window.deadline;
                existing->scheduled = localIso(displayEpoch(*existing));
                existing->scheduledDeadline =
                    localIso(existing->deadline);
                existing->notified = false;
                // Pending/missed are automatic states.  Re-evaluate them
                // against the refreshed window; user-confirmed/skipped
                // entries keep their status.
                if (existing->status == "pending"
                    || existing->status == "missed") {
                    if (now >= existing->deadline) {
                        if (m_settings->autoConfirm) {
                            existing->status = "auto";
                            existing->confirmedAt = localIso(now);
                        } else {
                            existing->status = "missed";
                            existing->confirmedAt.clear();
                        }
                    } else {
                        existing->status = "pending";
                        existing->confirmedAt.clear();
                    }
                }
                changed = true;
            }
            continue;
        }

        JournalEntry entry;
        entry.id = newId();
        entry.prayer = key;
        entry.date = dateKey;
        entry.start = window.start;
        entry.notify = window.notify;
        entry.deadline = window.deadline;
        entry.scheduled = localIso(displayEpoch(entry));
        entry.scheduledDeadline = localIso(entry.deadline);
        if (now >= entry.deadline) {
            if (m_settings->autoConfirm) {
                entry.status = "auto";
                entry.confirmedAt = localIso(now);
            } else {
                entry.status = "missed";
            }
        } else {
            entry.status = "pending";
        }
        entry.notified = false;
        list.push_back(entry);
        changed = true;
    }
    if (list.empty()) m_days.erase(dateKey);
    if (m_lastDay.empty() || dateKey > m_lastDay) m_lastDay = dateKey;
    return changed;
}

bool Journal::pruneHistoryInternal() {
    const int days = m_settings->historyDays;
    if (days <= 0) return false;
    const CivilDate today =
        todayCivil(m_now(), m_settings->effectiveOffset());
    // "Keep history, days" means the last N calendar days including today.
    const std::string cutoff = isoDate(addDays(today, -(days - 1)));
    bool changed = false;
    for (auto it = m_days.begin(); it != m_days.end();) {
        if (it->first >= cutoff) {
            ++it;
            continue;
        }
        std::vector<JournalEntry> kept;
        for (const JournalEntry &entry : it->second) {
            const int index = prayerIndex(entry.prayer);
            if (index < 0) continue;
            if (!tracked(index)) {
                // Never silently delete records of a temporarily untracked
                // prayer (for example Witr when it is disabled).
                kept.push_back(entry);
                continue;
            }
            if (entry.qada && entry.done()) {
                m_credit[index] -= 1;
            } else if (!entry.qada && entry.status == "missed") {
                m_credit[index] += 1;
            }
        }
        if (kept.empty()) {
            it = m_days.erase(it);
        } else {
            it->second = std::move(kept);
            ++it;
        }
        changed = true;
    }
    if (changed) invalidateDerived();
    return changed;
}

bool Journal::tick() {
    if (!m_engine || !m_engine->loaded()) return false;
    if (!m_settings->enabled) {
        // Remember that the journal was disabled so enabling it later starts
        // accounting from today instead of charging the disabled period.
        m_wasEnabled = false;
        return false;
    }
    const bool wasEnabled = m_wasEnabled;
    m_wasEnabled = true;
    const int64_t now = m_now();
    const double offset = m_settings->effectiveOffset();
    const CivilDate today = todayCivil(now, offset);
    const std::string todayKey = isoDate(today);

    const auto oldDays = m_days;
    int64_t oldQada[6];
    int64_t oldCredit[6];
    for (int i = 0; i < 6; ++i) {
        oldQada[i] = m_qada[i];
        oldCredit[i] = m_credit[i];
    }
    const std::string oldLastDay = m_lastDay;
    const bool oldBackupPending = m_backupPending;

    bool changed = false;
    CivilDate lastDate{};
    bool haveLast = !m_lastDay.empty() && parseIsoDate(m_lastDay, lastDate);
    if (!wasEnabled) {
        changed = ensureDay(today, now) || changed;
        if (m_lastDay != todayKey) {
            m_lastDay = todayKey;
            changed = true;
        }
    } else if (!haveLast) {
        changed = ensureDay(today, now) || changed;
    } else {
        int64_t gap = daysFromCivil(today.year,
                                    static_cast<unsigned>(today.month),
                                    static_cast<unsigned>(today.day))
            - daysFromCivil(lastDate.year,
                            static_cast<unsigned>(lastDate.month),
                            static_cast<unsigned>(lastDate.day));
        if (gap > 400) {
            // Very long gaps are not filled silently day by day.
            changed = ensureDay(today, now) || changed;
        } else {
            CivilDate date = addDays(lastDate, 1);
            int guard = 0;
            while (compareDates(date, today) < 0 && guard++ < 400) {
                changed = ensureDay(date, now) || changed;
                date = addDays(date, 1);
            }
            changed = ensureDay(today, now) || changed;
        }
    }
    if (changed) pruneHistoryInternal();

    for (auto &day : m_days) {
        for (JournalEntry &entry : day.second) {
            if (entry.qada) continue;
            const int index = prayerIndex(entry.prayer);
            if (index < 0 || !tracked(index)) continue;
            if (entry.pending() && now >= entry.deadline) {
                if (m_settings->autoConfirm) {
                    entry.status = "auto";
                    entry.confirmedAt = localIso(now);
                } else {
                    entry.status = "missed";
                }
                changed = true;
            }
        }
    }

    if (m_lastDay != todayKey) {
        m_lastDay = todayKey;
        changed = true;
    }
    if (!changed) return false;
    invalidateDerived();
    if (!save()) {
        m_days = oldDays;
        for (int i = 0; i < 6; ++i) {
            m_qada[i] = oldQada[i];
            m_credit[i] = oldCredit[i];
        }
        m_lastDay = oldLastDay;
        m_backupPending = oldBackupPending;
        invalidateDerived();
        return false;
    }
    return true;
}

void Journal::ensureToday() {
    (void)tick();
}

bool Journal::pruneHistory() {
    const auto oldDays = m_days;
    int64_t oldQada[6];
    int64_t oldCredit[6];
    for (int i = 0; i < 6; ++i) {
        oldQada[i] = m_qada[i];
        oldCredit[i] = m_credit[i];
    }
    const std::string oldLastDay = m_lastDay;
    const bool oldBackupPending = m_backupPending;
    bool changed = pruneHistoryInternal();
    if (!changed) return false;
    if (!save()) {
        m_days = oldDays;
        for (int i = 0; i < 6; ++i) {
            m_qada[i] = oldQada[i];
            m_credit[i] = oldCredit[i];
        }
        m_lastDay = oldLastDay;
        m_backupPending = oldBackupPending;
        invalidateDerived();
        return false;
    }
    return true;
}

std::vector<JournalEntry> Journal::entriesFor(const CivilDate &date) const {
    std::vector<JournalEntry> result;
    auto it = m_days.find(isoDate(date));
    if (it == m_days.end()) return result;
    for (const JournalEntry &entry : it->second) {
        if (tracked(prayerIndex(entry.prayer))) result.push_back(entry);
    }
    return result;
}

std::vector<JournalEntry> Journal::yesterdayPending(
    const CivilDate &today) const {
    std::vector<JournalEntry> result;
    auto it = m_days.find(isoDate(addDays(today, -1)));
    if (it == m_days.end()) return result;
    for (const JournalEntry &entry : it->second) {
        if (entry.qada || !entry.pending()) continue;
        if (!tracked(prayerIndex(entry.prayer))) continue;
        if (entry.prayer == "isha" || entry.prayer == "witr") {
            result.push_back(entry);
        }
    }
    return result;
}

std::vector<JournalEntry> Journal::allEntries() const {
    std::vector<JournalEntry> result;
    for (const auto &day : m_days) {
        for (const JournalEntry &entry : day.second) {
            if (tracked(prayerIndex(entry.prayer))) result.push_back(entry);
        }
    }
    std::sort(result.begin(), result.end(),
              [](const JournalEntry &a, const JournalEntry &b) {
                  if (a.date != b.date) return a.date > b.date;
                  return prayerIndex(a.prayer) < prayerIndex(b.prayer);
              });
    return result;
}

std::vector<JournalEntry> Journal::history(const std::string &search) const {
    std::vector<JournalEntry> result;
    const std::vector<std::string> tokens = searchTokens(search);
    for (const JournalEntry &entry : allEntries()) {
        if (!tokens.empty()) {
            const int index = prayerIndex(entry.prayer);
            std::string haystack = entry.date + " " + prettyDateIso(entry.date)
                + " " + entry.prayer + " " + utf8(prayerNameRu(index)) + " "
                + utf8(prayerName(index)) + " "
                + entry.status + " " + utf8(statusLabelRu(entry.status)) + " "
                + utf8(statusLabel(entry.status)) + " "
                + entry.confirmedAt + " " + entry.note;
            if (entry.qada) {
                haystack += " qada када восполнено восполнен";
            }
            haystack = lowerUtf8(haystack);
            bool match = true;
            for (const std::string &token : tokens) {
                if (haystack.find(token) == std::string::npos) {
                    match = false;
                    break;
                }
            }
            if (!match) continue;
        }
        result.push_back(entry);
    }
    return result;
}

JournalStats Journal::statistics() const {
    syncCacheKey();
    if (m_statsValid) return m_cachedStats;
    JournalStats st;
    for (int i = 0; i < 6; ++i) {
        if (tracked(i)) st.totalQada += qadaDebt(i);
    }

    auto inspectDay = [this](const std::vector<JournalEntry> &entries,
                             bool &anyScheduled, bool &perfect,
                             bool &hasFailure) {
        anyScheduled = false;
        perfect = true;
        hasFailure = false;
        for (const JournalEntry &entry : entries) {
            const int index = prayerIndex(entry.prayer);
            if (index < 0 || !tracked(index) || entry.qada) continue;
            anyScheduled = true;
            if (!entry.done()) perfect = false;
            if (entry.status == "missed" || entry.status == "skipped") {
                hasFailure = true;
            }
        }
        if (!anyScheduled) perfect = false;
    };

    bool havePrev = false;
    CivilDate prevDate{};
    int run = 0;
    for (const auto &day : m_days) {
        CivilDate date{};
        if (!parseIsoDate(day.first, date)) continue;
        for (const JournalEntry &entry : day.second) {
            const int index = prayerIndex(entry.prayer);
            if (index < 0 || !tracked(index)) continue;
            ++st.totalEntries;
            if (entry.qada) {
                ++st.qadaEntries;
                ++st.prayerQada[index];
                continue;
            }
            ++st.scheduledTotal;
            if (entry.status == "pending") {
                ++st.pending;
            } else if (entry.status == "confirmed") {
                ++st.confirmed;
                ++st.prayerDone[index];
            } else if (entry.status == "auto") {
                ++st.autoCount;
                ++st.prayerDone[index];
            } else if (entry.status == "skipped") {
                ++st.skipped;
            } else if (entry.status == "missed") {
                ++st.missed;
                ++st.prayerMissed[index];
            } else if (entry.status == "made-up") {
                ++st.madeUp;
                ++st.prayerDone[index];
            }
        }

        bool anyScheduled = false;
        bool perfect = false;
        bool hasFailure = false;
        inspectDay(day.second, anyScheduled, perfect, hasFailure);
        if (!anyScheduled) {
            run = 0;
            havePrev = false;
            continue;
        }
        ++st.trackedDays;
        if (perfect) ++st.perfectDays;
        const bool consecutive =
            havePrev && compareDates(addDays(prevDate, 1), date) == 0;
        if (perfect) {
            run = consecutive ? run + 1 : 1;
            if (run > st.longestStreak) st.longestStreak = run;
        } else {
            run = 0;
        }
        prevDate = date;
        havePrev = true;
    }

    if (m_settings->enabled) {
        const CivilDate today =
            todayCivil(m_now(), m_settings->effectiveOffset());
        CivilDate date = today;
        for (int guard = 0; guard < 3700; ++guard) {
            auto it = m_days.find(isoDate(date));
            if (it == m_days.end()) break;
            bool anyScheduled = false;
            bool perfect = false;
            bool hasFailure = false;
            inspectDay(it->second, anyScheduled, perfect, hasFailure);
            if (!anyScheduled) break;
            if (perfect) {
                ++st.currentStreak;
            } else if (compareDates(date, today) == 0 && !hasFailure) {
                // Today still has pending prayers: do not break the streak.
            } else {
                break;
            }
            date = addDays(date, -1);
        }
    }
    m_cachedStats = st;
    m_statsValid = true;
    return m_cachedStats;
}
JournalEntry Journal::entry(const std::string &id) const {
    const JournalEntry *found = find(id);
    return found ? *found : JournalEntry{};
}

JournalEntry Journal::activeReminder() const {
    JournalEntry best;
    if (!m_settings->enabled || !m_settings->notify) return best;
    const int64_t now = m_now();
    const int64_t delaySeconds =
        static_cast<int64_t>(std::max(0, m_settings->notifyDelayMinutes)) * 60;
    for (const auto &day : m_days) {
        for (const JournalEntry &entry : day.second) {
            if (entry.qada || !entry.pending()) continue;
            const int index = prayerIndex(entry.prayer);
            if (index < 0 || !tracked(index)) continue;
            if (entry.notify <= 0 || now < entry.notify + delaySeconds
                || now >= entry.deadline) {
                continue;
            }
            if (best.id.empty() || entry.notify > best.notify) best = entry;
        }
    }
    return best;
}

bool Journal::markNotified(const std::string &id) {
    JournalEntry *entry = find(id);
    if (!entry || entry->notified) return false;
    const bool oldNotified = entry->notified;
    const bool oldBackup = m_backupPending;
    entry->notified = true;
    invalidateDerived();
    if (!save()) {
        entry->notified = oldNotified;
        m_backupPending = oldBackup;
        invalidateDerived();
        return false;
    }
    return true;
}

bool Journal::isConfirmable(const JournalEntry &entry) const {
    if (!entry.pending()) return false;
    const int64_t now = m_now();
    return now >= entry.start && now < entry.deadline;
}

bool Journal::confirm(const std::string &id) {
    JournalEntry *entry = find(id);
    if (!entry || !isConfirmable(*entry)) return false;
    const JournalEntry old = *entry;
    const bool oldBackup = m_backupPending;
    entry->status = "confirmed";
    entry->confirmedAt = localIso(m_now());
    invalidateDerived();
    if (!save()) {
        *entry = old;
        m_backupPending = oldBackup;
        invalidateDerived();
        return false;
    }
    return true;
}

bool Journal::skip(const std::string &id) {
    JournalEntry *entry = find(id);
    if (!entry || !entry->pending() || m_now() < entry->start) return false;
    const JournalEntry old = *entry;
    const bool oldBackup = m_backupPending;
    entry->status = "skipped";
    entry->confirmedAt = localIso(m_now());
    invalidateDerived();
    if (!save()) {
        *entry = old;
        m_backupPending = oldBackup;
        invalidateDerived();
        return false;
    }
    return true;
}

bool Journal::markMadeUp(const std::string &id) {
    JournalEntry *entry = find(id);
    if (!entry || entry->qada || entry->done()) return false;
    if (entry->status != "missed" && entry->status != "skipped") {
        return false;
    }
    const JournalEntry old = *entry;
    const bool oldBackup = m_backupPending;
    entry->status = "made-up";
    entry->confirmedAt = localIso(m_now());
    entry->notified = true;
    invalidateDerived();
    if (!save()) {
        *entry = old;
        m_backupPending = oldBackup;
        invalidateDerived();
        return false;
    }
    return true;
}

bool Journal::updateEntry(const JournalEntry &updated) {
    JournalEntry *entry = find(updated.id);
    if (!entry) return false;
    if (!validStatus(updated.status)) return false;
    const JournalEntry old = *entry;
    const bool oldBackup = m_backupPending;
    entry->status = updated.status;
    entry->note = updated.note;
    if (entry->done()) {
        if (entry->confirmedAt.empty()) entry->confirmedAt = localIso(m_now());
    } else {
        // A non-completed entry must not keep the timestamp of a previous
        // confirmation/made-up mark.
        entry->confirmedAt.clear();
    }
    invalidateDerived();
    if (!save()) {
        *entry = old;
        m_backupPending = oldBackup;
        invalidateDerived();
        return false;
    }
    return true;
}

bool Journal::removeEntry(const std::string &id) {
    for (auto day = m_days.begin(); day != m_days.end(); ++day) {
        auto &list = day->second;
        for (size_t i = 0; i < list.size(); ++i) {
            if (list[i].id != id) continue;
            const JournalEntry removed = list[i];
            const std::string dayKey = day->first;
            const bool oldBackup = m_backupPending;
            list.erase(list.begin() + static_cast<std::ptrdiff_t>(i));
            if (list.empty()) m_days.erase(day);
            invalidateDerived();
            if (!save()) {
                m_days[dayKey].insert(
                    m_days[dayKey].begin() + static_cast<std::ptrdiff_t>(i),
                    removed);
                m_backupPending = oldBackup;
                invalidateDerived();
                return false;
            }
            return true;
        }
    }
    return false;
}

bool Journal::addQada(const std::string &prayer, const CivilDate &date,
                      const std::string &note, int count) {
    const int index = prayerIndex(prayer);
    if (index < 0 || !tracked(index) || !validCivilDate(date) || count <= 0
        || count > 1000000) {
        m_lastError = L"Намаз не отслеживается или указано неверное количество.";
        return false;
    }
    static constexpr size_t kMaxJournalEntries = 200000;
    size_t existing = 0;
    for (const auto &day : m_days) existing += day.second.size();
    if (existing + static_cast<size_t>(count) > kMaxJournalEntries) {
        m_lastError = L"Журнал достиг предельного размера ("
            + std::to_wstring(kMaxJournalEntries)
            + L" записей). Уменьшите количество или очистите историю.";
        return false;
    }
    const int64_t now = m_now();
    const std::string dateKey = isoDate(date);
    auto dayIt = m_days.find(dateKey);
    const bool hadDay = dayIt != m_days.end();
    const size_t oldSize = hadDay ? dayIt->second.size() : 0;
    const std::string oldLastDay = m_lastDay;
    const bool oldBackup = m_backupPending;
    for (int i = 0; i < count; ++i) {
        JournalEntry entry;
        entry.id = newId();
        entry.prayer = prayer;
        entry.date = dateKey;
        entry.qada = true;
        entry.status = "confirmed";
        entry.confirmedAt = localIso(now);
        entry.scheduled = entry.confirmedAt;
        entry.scheduledDeadline = entry.confirmedAt;
        entry.start = now;
        entry.notify = now;
        entry.deadline = now;
        entry.note = note;
        entry.notified = true;
        m_days[entry.date].push_back(entry);
    }
    if (m_lastDay.empty() || dateKey > m_lastDay) m_lastDay = dateKey;
    invalidateDerived();
    if (!save()) {
        if (hadDay) {
            m_days[dateKey].resize(oldSize);
        } else {
            m_days.erase(dateKey);
        }
        m_lastDay = oldLastDay;
        m_backupPending = oldBackup;
        invalidateDerived();
        return false;
    }
    return true;
}

int64_t Journal::initialQada(int index) const {
    if (index < 0 || index >= 6) return 0;
    return m_qada[index];
}

int64_t Journal::qadaCredit(int index) const {
    if (index < 0 || index >= 6) return 0;
    return m_credit[index];
}

bool Journal::setInitialQada(int index, int64_t value) {
    if (index < 0 || index >= 6) return false;
    const int64_t oldValue = m_qada[index];
    const bool oldBackup = m_backupPending;
    m_qada[index] = std::max<int64_t>(0, value);
    invalidateDerived();
    if (!save()) {
        m_qada[index] = oldValue;
        m_backupPending = oldBackup;
        invalidateDerived();
        return false;
    }
    return true;
}

bool Journal::derivedKeyMatches() const {
    if (m_cacheGeneration != m_generation) return false;
    if (m_cacheWitr != (m_settings->witr ? "1" : "0")) return false;
    if (m_cacheEnabled != m_settings->enabled) return false;
    const CivilDate today =
        todayCivil(m_now(), m_settings->effectiveOffset());
    return m_cacheToday == isoDate(today);
}

void Journal::invalidateDerived() const {
    ++m_generation;
    m_debtValid = false;
    m_statsValid = false;
}

void Journal::syncCacheKey() const {
    if (derivedKeyMatches()) return;
    m_cacheGeneration = m_generation;
    m_cacheWitr = m_settings->witr ? "1" : "0";
    m_cacheEnabled = m_settings->enabled;
    const CivilDate today =
        todayCivil(m_now(), m_settings->effectiveOffset());
    m_cacheToday = isoDate(today);
    m_debtValid = false;
    m_statsValid = false;
}

void Journal::ensureDebtCache() const {
    syncCacheKey();
    if (m_debtValid) return;
    int64_t debt[6];
    for (int i = 0; i < 6; ++i) {
        debt[i] = m_qada[i] + m_credit[i];
    }
    for (const auto &day : m_days) {
        for (const JournalEntry &entry : day.second) {
            const int index = prayerIndex(entry.prayer);
            if (index < 0 || !tracked(index)) continue;
            if (entry.qada && entry.done()) {
                debt[index] -= 1;
            } else if (!entry.qada && entry.status == "missed") {
                debt[index] += 1;
            }
        }
    }
    for (int i = 0; i < 6; ++i) {
        m_cachedDebt[i] = tracked(i) ? std::max<int64_t>(0, debt[i]) : 0;
    }
    m_debtValid = true;
}

int64_t Journal::qadaDebt(int index) const {
    if (index < 0 || index >= 6 || !tracked(index)) return 0;
    ensureDebtCache();
    return m_cachedDebt[index];
}

int64_t Journal::qadaDebtExcluding(const std::string &id, int index) const {
    if (index < 0 || index >= 6 || !tracked(index)) return 0;
    int64_t debt = m_qada[index] + m_credit[index];
    const std::string key = prayerKey(index);
    for (const auto &day : m_days) {
        for (const JournalEntry &entry : day.second) {
            if (entry.id == id || entry.prayer != key) continue;
            if (entry.qada && entry.done()) {
                debt -= 1;
            } else if (!entry.qada && entry.status == "missed") {
                debt += 1;
            }
        }
    }
    return std::max<int64_t>(0, debt);
}

bool Journal::exportCsv(const std::wstring &path) const {
    std::string out = "\xEF\xBB\xBF";
    out += "Date,Prayer,Status,Scheduled,Confirmed at,Qada\r\n";
    for (const JournalEntry &entry : allEntries()) {
        const int index = prayerIndex(entry.prayer);
        std::string scheduled = entry.scheduled;
        if (scheduled.empty()) {
            const int64_t moment = displayEpoch(entry);
            if (moment > 0) {
                scheduled = isoLocalDateTime(
                    moment, m_settings->effectiveOffset());
            }
        }
        out += csvQuote(entry.date);
        out += ",";
        out += csvQuote(utf8(prayerName(index)));
        out += ",";
        out += csvQuote(utf8(statusLabel(entry.status)));
        out += ",";
        out += csvQuote(scheduled);
        out += ",";
        out += csvQuote(entry.confirmedAt);
        out += ",";
        out += entry.qada ? "1" : "0";
        out += "\r\n";
    }
    return writeFileAtomicUtf8(path, out);
}

JournalLoadResult Journal::load(std::string *error) {
    if (error) error->clear();
    auto fail = [&](const std::wstring &message) {
        if (error) *error = utf8(message);
        return JournalLoadResult::CorruptOrUnreadable;
    };
    if (m_path.empty()) {
        return fail(L"Путь к файлу журнала не задан.");
    }
    DWORD attributes = GetFileAttributesW(m_path.c_str());
    if (attributes == INVALID_FILE_ATTRIBUTES) {
        const DWORD code = GetLastError();
        if (code == ERROR_FILE_NOT_FOUND || code == ERROR_PATH_NOT_FOUND
            || code == ERROR_INVALID_NAME) {
            return JournalLoadResult::NotFound;
        }
        return fail(L"Не удалось получить доступ к файлу журнала: "
                    + systemErrorText(code));
    }
    if (attributes & FILE_ATTRIBUTE_DIRECTORY) {
        return fail(L"Путь к журналу указывает на каталог.");
    }
    std::string text;
    std::wstring readError;
    constexpr size_t kMaxJournalBytes = 256u * 1024u * 1024u;
    if (!readFileUtf8(m_path, text, kMaxJournalBytes, &readError)) {
        return fail(L"Не удалось прочитать файл журнала: " + readError);
    }
    std::string parseError;
    Json root = Json::parse(text, &parseError);
    if (!root.isObject()) {
        return fail(L"Файл журнала повреждён"
                    + (parseError.empty() ? std::wstring()
                                          : L": " + wide(parseError)));
    }
    if (!root.has("days") && !root.has("qada") && !root.has("version")) {
        return fail(L"Файл журнала не содержит данных журнала.");
    }

    int64_t qada[6] = {0, 0, 0, 0, 0, 0};
    int64_t credit[6] = {0, 0, 0, 0, 0, 0};
    const Json &qadaJson = root.get("qada");
    if (qadaJson.isObject()) {
        for (int i = 0; i < 6; ++i) {
            const Json &value = qadaJson.get(prayerKey(i));
            if (value.isNumber()) {
                qada[i] = std::max<int64_t>(0, value.asInt64());
            }
        }
    }
    const Json &creditJson = root.get("qada_credit");
    if (creditJson.isObject()) {
        for (int i = 0; i < 6; ++i) {
            const Json &value = creditJson.get(prayerKey(i));
            if (value.isNumber()) credit[i] = value.asInt64();
        }
    }

    std::map<std::string, std::vector<JournalEntry>> days;
    std::set<std::string> seenIds;
    const Json &daysJson = root.get("days");
    if (daysJson.isObject()) {
        for (const auto &dayItem : daysJson.object()) {
            CivilDate dayDate{};
            if (!parseIsoDate(dayItem.first, dayDate)) continue;
            if (!dayItem.second.isArray()) continue;
            const std::string canonicalDate = isoDate(dayDate);
            std::vector<JournalEntry> list;
            for (const Json &value : dayItem.second.array()) {
                if (!value.isObject()) continue;
                JournalEntry entry;
                entry.id = value.get("id").asString();
                if (entry.id.empty() || seenIds.count(entry.id)) {
                    entry.id = newId();
                }
                seenIds.insert(entry.id);
                entry.prayer = value.get("prayer").asString();
                if (prayerIndex(entry.prayer) < 0) continue;
                entry.date = canonicalDate;
                entry.scheduled = value.get("scheduled").asString();
                entry.scheduledDeadline =
                    value.get("scheduled_deadline").asString();
                entry.start = value.get("start_epoch").asInt64();
                entry.notify = value.get("notify_epoch").asInt64();
                if (entry.notify <= 0) entry.notify = entry.start;
                entry.deadline = value.get("deadline_epoch").asInt64();
                if (!value.get("qada").asBool(false)
                    && entry.start > 0 && entry.deadline > 0
                    && entry.deadline < entry.start) {
                    entry.deadline = entry.start;
                }
                entry.status = value.get("status").asString("pending");
                if (!validStatus(entry.status)) entry.status = "pending";
                entry.confirmedAt = value.get("confirmed_at").asString();
                entry.note = value.get("note").asString();
                entry.qada = value.get("qada").asBool(false);
                entry.notified = value.get("notified").asBool(false);
                list.push_back(entry);
            }
            if (!list.empty()) days[canonicalDate] = std::move(list);
        }
    }

    std::string last = root.get("last_day").asString();
    CivilDate parsedLast{};
    if (!parseIsoDate(last, parsedLast)) last.clear();
    if (!days.empty() && (last.empty() || days.rbegin()->first > last)) {
        last = days.rbegin()->first;
    }

    m_qada[0] = qada[0];
    m_qada[1] = qada[1];
    m_qada[2] = qada[2];
    m_qada[3] = qada[3];
    m_qada[4] = qada[4];
    m_qada[5] = qada[5];
    m_credit[0] = credit[0];
    m_credit[1] = credit[1];
    m_credit[2] = credit[2];
    m_credit[3] = credit[3];
    m_credit[4] = credit[4];
    m_credit[5] = credit[5];
    m_days = std::move(days);
    m_lastDay = last;
    m_backupPending = true;
    m_lastError.clear();
    invalidateDerived();
    return JournalLoadResult::Loaded;
}

bool Journal::backupBeforeOverwrite() {
    if (!m_backupPending) return true;
    if (GetFileAttributesW(m_path.c_str()) == INVALID_FILE_ATTRIBUTES) {
        m_backupPending = false;
        return true;
    }
    std::wstring backup = m_path;
    size_t slash = backup.find_last_of(L"\\/");
    size_t dot = backup.rfind(L'.');
    if (dot != std::wstring::npos
        && (slash == std::wstring::npos || dot > slash)) {
        backup = backup.substr(0, dot) + L".bak.json";
    } else {
        backup += L".bak";
    }
    if (!CopyFileW(m_path.c_str(), backup.c_str(), FALSE)) {
        m_lastError = L"Не удалось создать резервную копию журнала "
            + backup + L": " + systemErrorText(GetLastError());
        return false;
    }
    m_backupPending = false;
    return true;
}

bool Journal::save() {
    m_lastError.clear();
    if (m_path.empty()) {
        m_lastError = L"Путь к файлу журнала не задан.";
        return false;
    }
    if (!backupBeforeOverwrite()) return false;
    Json root = Json::makeObject();
    root.set("version", 1);
    root.set("settings", m_settings->toJournalSettings());

    Json qada = Json::makeObject();
    for (int i = 0; i < 6; ++i) {
        qada.set(prayerKey(i), static_cast<int64_t>(m_qada[i]));
    }
    root.set("qada", qada);
    Json credit = Json::makeObject();
    bool hasCredit = false;
    for (int i = 0; i < 6; ++i) {
        credit.set(prayerKey(i), static_cast<int64_t>(m_credit[i]));
        if (m_credit[i] != 0) hasCredit = true;
    }
    if (hasCredit) root.set("qada_credit", credit);

    Json days = Json::makeObject();
    size_t totalEntries = 0;
    for (const auto &day : m_days) {
        totalEntries += day.second.size();
        Json list = Json::makeArray();
        for (const JournalEntry &entry : day.second) {
            Json item = Json::makeObject();
            item.set("id", entry.id);
            item.set("prayer", entry.prayer);
            item.set("date", entry.date);
            item.set("scheduled", entry.scheduled);
            if (!entry.scheduledDeadline.empty()) {
                item.set("scheduled_deadline", entry.scheduledDeadline);
            }
            item.set("start_epoch", entry.start);
            item.set("notify_epoch", entry.notify);
            item.set("deadline_epoch", entry.deadline);
            item.set("status", entry.status);
            item.set("confirmed_at", entry.confirmedAt);
            item.set("note", entry.note);
            item.set("qada", entry.qada);
            item.set("notified", entry.notified);
            list.push(item);
        }
        days.set(day.first, std::move(list));
    }
    root.set("days", days);
    if (!m_lastDay.empty()) root.set("last_day", m_lastDay);
    const std::string payload =
        root.dump(totalEntries > 1000 ? 0 : 2);
    bool ok = m_writer ? m_writer(m_path, payload) : false;
    if (!ok) {
        if (m_lastError.empty()) {
            m_lastError = L"Не удалось записать файл журнала ";
            m_lastError += m_path;
        }
        return false;
    }
    return true;
}

bool Journal::reset() {
    const auto oldDays = m_days;
    const std::string oldLastDay = m_lastDay;
    int64_t oldQada[6];
    int64_t oldCredit[6];
    for (int i = 0; i < 6; ++i) {
        oldQada[i] = m_qada[i];
        oldCredit[i] = m_credit[i];
    }
    const bool oldBackup = m_backupPending;
    m_days.clear();
    m_lastDay.clear();
    for (int64_t &value : m_qada) value = 0;
    for (int64_t &value : m_credit) value = 0;
    invalidateDerived();
    tick();
    if (!save()) {
        m_days = oldDays;
        m_lastDay = oldLastDay;
        for (int i = 0; i < 6; ++i) {
            m_qada[i] = oldQada[i];
            m_credit[i] = oldCredit[i];
        }
        m_backupPending = oldBackup;
        invalidateDerived();
        return false;
    }
    return true;
}
