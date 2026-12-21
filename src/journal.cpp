#include "journal.h"

#include "json.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <optional>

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
    const std::string cutoff = isoDate(addDays(today, -days));
    bool changed = false;
    for (auto it = m_days.begin(); it != m_days.end();) {
        if (it->first >= cutoff) {
            ++it;
            continue;
        }
        for (const JournalEntry &entry : it->second) {
            const int index = prayerIndex(entry.prayer);
            if (index < 0 || !tracked(index)) continue;
            if (entry.qada && entry.done()) {
                m_qada[index] = std::max<int64_t>(0, m_qada[index] - 1);
            } else if (!entry.qada && entry.status == "missed") {
                m_qada[index] += 1;
            }
        }
        it = m_days.erase(it);
        changed = true;
    }
    return changed;
}

bool Journal::tick() {
    if (!m_settings->enabled) return false;
    const int64_t now = m_now();
    const double offset = m_settings->effectiveOffset();
    const CivilDate today = todayCivil(now, offset);

    bool changed = false;
    CivilDate lastDate{};
    bool haveLast = !m_lastDay.empty() && parseIsoDate(m_lastDay, lastDate);
    if (!haveLast) {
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

    const std::string todayKey = isoDate(today);
    if (m_lastDay != todayKey) {
        m_lastDay = todayKey;
        changed = true;
    }
    if (changed) save();
    return changed;
}

void Journal::ensureToday() {
    (void)tick();
}

bool Journal::pruneHistory() {
    bool changed = pruneHistoryInternal();
    if (changed) save();
    return changed;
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
    return st;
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
    entry->notified = true;
    save();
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
    entry->status = "confirmed";
    entry->confirmedAt = localIso(m_now());
    save();
    return true;
}

bool Journal::skip(const std::string &id) {
    JournalEntry *entry = find(id);
    if (!entry || !entry->pending() || m_now() < entry->start) return false;
    entry->status = "skipped";
    entry->confirmedAt = localIso(m_now());
    save();
    return true;
}

bool Journal::markMadeUp(const std::string &id) {
    JournalEntry *entry = find(id);
    if (!entry || entry->qada || entry->done()) return false;
    if (entry->status != "missed" && entry->status != "skipped") {
        return false;
    }
    entry->status = "made-up";
    entry->confirmedAt = localIso(m_now());
    entry->notified = true;
    save();
    return true;
}

bool Journal::updateEntry(const JournalEntry &updated) {
    JournalEntry *entry = find(updated.id);
    if (!entry) return false;
    if (!validStatus(updated.status)) return false;
    entry->status = updated.status;
    entry->note = updated.note;
    if (entry->done()) {
        if (entry->confirmedAt.empty()) entry->confirmedAt = localIso(m_now());
    } else if (entry->status == "pending") {
        entry->confirmedAt.clear();
    }
    save();
    return true;
}

bool Journal::removeEntry(const std::string &id) {
    for (auto day = m_days.begin(); day != m_days.end(); ++day) {
        auto &list = day->second;
        for (auto it = list.begin(); it != list.end(); ++it) {
            if (it->id == id) {
                list.erase(it);
                if (list.empty()) m_days.erase(day);
                save();
                return true;
            }
        }
    }
    return false;
}

bool Journal::addQada(const std::string &prayer, const CivilDate &date,
                      const std::string &note, int count) {
    if (prayerIndex(prayer) < 0 || !validCivilDate(date) || count <= 0
        || count > 1000000) {
        return false;
    }
    const int64_t now = m_now();
    const std::string dateKey = isoDate(date);
    for (int i = 0; i < count; ++i) {
        JournalEntry entry;
        entry.id = newId();
        entry.prayer = prayer;
        entry.date = dateKey;
        entry.qada = true;
        entry.status = "confirmed";
        entry.confirmedAt = localIso(now);
        entry.scheduled = entry.confirmedAt;
        entry.start = now;
        entry.notify = now;
        entry.deadline = now;
        entry.note = note;
        entry.notified = true;
        m_days[entry.date].push_back(entry);
    }
    save();
    return true;
}

int64_t Journal::initialQada(int index) const {
    if (index < 0 || index >= 6) return 0;
    return m_qada[index];
}

void Journal::setInitialQada(int index, int64_t value) {
    if (index < 0 || index >= 6) return;
    m_qada[index] = std::max<int64_t>(0, value);
    save();
}

int64_t Journal::qadaDebt(int index) const {
    if (index < 0 || index >= 6 || !tracked(index)) return 0;
    int64_t debt = m_qada[index];
    const std::string key = prayerKey(index);
    for (const auto &day : m_days) {
        for (const JournalEntry &entry : day.second) {
            if (entry.prayer != key) continue;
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
    const double offset = m_settings->effectiveOffset();
    for (const JournalEntry &entry : allEntries()) {
        const int index = prayerIndex(entry.prayer);
        std::string scheduled = entry.scheduled;
        const int64_t moment = displayEpoch(entry);
        if (moment > 0) scheduled = isoLocalDateTime(moment, offset);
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

bool Journal::load() {
    std::string text;
    if (m_path.empty() || !readFileUtf8(m_path, text)) return false;
    std::string error;
    Json root = Json::parse(text, &error);
    if (!root.isObject()) return false;

    const Json &qada = root.get("qada");
    if (qada.isObject()) {
        for (int i = 0; i < 6; ++i) {
            const Json &value = qada.get(prayerKey(i));
            if (value.isNumber()) {
                m_qada[i] = std::max<int64_t>(0, value.asInt64());
            }
        }
    }

    m_days.clear();
    m_lastDay.clear();
    const Json &days = root.get("days");
    if (days.isObject()) {
        for (const auto &dayItem : days.object()) {
            CivilDate dayDate{};
            if (!parseIsoDate(dayItem.first, dayDate)) continue;
            if (!dayItem.second.isArray()) continue;
            std::vector<JournalEntry> list;
            for (const Json &value : dayItem.second.array()) {
                if (!value.isObject()) continue;
                JournalEntry entry;
                entry.id = value.get("id").asString();
                if (entry.id.empty()) entry.id = newId();
                entry.prayer = value.get("prayer").asString();
                if (prayerIndex(entry.prayer) < 0) continue;
                CivilDate entryDate{};
                if (!parseIsoDate(value.get("date").asString(), entryDate)) {
                    entryDate = dayDate;
                }
                entry.date = isoDate(entryDate);
                entry.scheduled = value.get("scheduled").asString();
                entry.start = value.get("start_epoch").asInt64();
                entry.notify = value.get("notify_epoch").asInt64();
                if (entry.notify <= 0) entry.notify = entry.start;
                entry.deadline = value.get("deadline_epoch").asInt64();
                entry.status = value.get("status").asString("pending");
                if (!validStatus(entry.status)) entry.status = "pending";
                entry.confirmedAt = value.get("confirmed_at").asString();
                entry.note = value.get("note").asString();
                entry.qada = value.get("qada").asBool(false);
                entry.notified = value.get("notified").asBool(false);
                list.push_back(entry);
            }
            if (!list.empty()) m_days[dayItem.first] = std::move(list);
        }
    }

    std::string last = root.get("last_day").asString();
    CivilDate parsedLast{};
    if (!parseIsoDate(last, parsedLast)) last.clear();
    if (!m_days.empty()
        && (last.empty() || m_days.rbegin()->first > last)) {
        last = m_days.rbegin()->first;
    }
    m_lastDay = last;
    return true;
}

bool Journal::save() {
    if (m_path.empty()) return false;
    Json root = Json::makeObject();
    root.set("version", 1);
    root.set("settings", m_settings->toJournalSettings());

    Json qada = Json::makeObject();
    for (int i = 0; i < 6; ++i) {
        qada.set(prayerKey(i), static_cast<int64_t>(m_qada[i]));
    }
    root.set("qada", qada);

    Json days = Json::makeObject();
    for (const auto &day : m_days) {
        Json list = Json::makeArray();
        for (const JournalEntry &entry : day.second) {
            Json item = Json::makeObject();
            item.set("id", entry.id);
            item.set("prayer", entry.prayer);
            item.set("date", entry.date);
            item.set("scheduled", entry.scheduled);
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
    return writeFileAtomicUtf8(m_path, root.dump(2));
}

void Journal::reset() {
    m_days.clear();
    m_lastDay.clear();
    for (int64_t &value : m_qada) value = 0;
    tick();
    save();
}
