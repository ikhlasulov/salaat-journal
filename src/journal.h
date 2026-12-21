#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "engine.h"
#include "settings.h"
#include "util.h"

enum class JournalLoadResult { NotFound, Loaded, CorruptOrUnreadable };

struct JournalEntry {
    std::string id;
    std::string prayer;
    std::string date;       // ISO date of the night/day the prayer belongs to
    std::string scheduled;  // ISO local snapshot, never rewritten
    std::string scheduledDeadline;  // ISO local snapshot of the deadline
    int64_t start = 0;
    int64_t notify = 0;
    int64_t deadline = 0;
    std::string status = "pending";
    std::string confirmedAt;
    std::string note;
    bool qada = false;
    bool notified = false;

    bool pending() const { return status == "pending"; }
    bool done() const {
        return status == "confirmed" || status == "auto"
            || status == "made-up";
    }
};

struct PrayerWindow {
    bool available = false;
    int64_t start = 0;
    int64_t notify = 0;
    int64_t deadline = 0;
};

struct PrayerDay {
    CivilDate date;
    PrayerWindow prayers[6];
};

struct JournalStats {
    int totalEntries = 0;   // all tracked entries, including qada
    int scheduledTotal = 0; // non-qada tracked entries
    int pending = 0;
    int confirmed = 0;
    int autoCount = 0;
    int skipped = 0;
    int missed = 0;
    int madeUp = 0;         // scheduled entries manually marked made-up
    int qadaEntries = 0;    // added via "Восполнить" or pruned
    int trackedDays = 0;
    int perfectDays = 0;
    int currentStreak = 0;
    int longestStreak = 0;
    int64_t totalQada = 0;
    int prayerDone[6] = {};
    int prayerMissed[6] = {};
    int prayerQada[6] = {};
};

class Journal {
public:
    Journal(AppSettings *settings, SalaatEngine *engine);

    void setStoragePath(const std::wstring &path) { m_path = path; }
    const std::wstring &storagePath() const { return m_path; }
    void setNowProvider(std::function<int64_t()> provider);
    int64_t nowEpoch() const;
    void setWriterForTests(
        std::function<bool(const std::wstring &, const std::string &)> writer);

    JournalLoadResult load(std::string *error = nullptr);
    bool save();
    bool reset();
    void ensureToday();
    bool tick();
    const std::wstring &lastError() const { return m_lastError; }

    bool tracked(int index) const;
    PrayerDay windowsFor(const CivilDate &date) const;
    int64_t displayEpoch(const JournalEntry &entry) const;

    std::vector<JournalEntry> entriesFor(const CivilDate &date) const;
    std::vector<JournalEntry> yesterdayPending(const CivilDate &today) const;
    std::vector<JournalEntry> allEntries() const;
    std::vector<JournalEntry> history(const std::string &search = {}) const;
    JournalStats statistics() const;
    JournalEntry entry(const std::string &id) const;
    JournalEntry activeReminder() const;

    bool markNotified(const std::string &id);
    bool isConfirmable(const JournalEntry &entry) const;
    bool confirm(const std::string &id);
    bool skip(const std::string &id);
    bool markMadeUp(const std::string &id);
    bool updateEntry(const JournalEntry &updated);
    bool removeEntry(const std::string &id);
    bool addQada(const std::string &prayer, const CivilDate &date,
                 const std::string &note, int count = 1);

    bool pruneHistory();
    bool exportCsv(const std::wstring &path) const;

    int64_t initialQada(int index) const;
    bool setInitialQada(int index, int64_t value);
    int64_t qadaDebt(int index) const;
    int64_t qadaDebtExcluding(const std::string &id, int index) const;
    int64_t qadaCredit(int index) const;

private:
    PrayerDay timesFor(const CivilDate &date) const;
    bool ensureDay(const CivilDate &date, int64_t now);
    bool pruneHistoryInternal();
    std::vector<JournalEntry> *dayList(const CivilDate &date);
    JournalEntry *find(const std::string &id);
    const JournalEntry *find(const std::string &id) const;
    std::string localIso(int64_t epoch) const;
    void invalidateDerived() const;
    void ensureDebtCache() const;
    void syncCacheKey() const;
    bool derivedKeyMatches() const;
    bool backupBeforeOverwrite();

    AppSettings *m_settings;
    SalaatEngine *m_engine;
    std::function<int64_t()> m_now;
    std::function<bool(const std::wstring &, const std::string &)> m_writer;
    std::wstring m_path;
    int64_t m_qada[6] = {0, 0, 0, 0, 0, 0};
    int64_t m_credit[6] = {0, 0, 0, 0, 0, 0};
    std::map<std::string, std::vector<JournalEntry>> m_days;
    std::string m_lastDay;
    bool m_wasEnabled = true;
    bool m_backupPending = false;
    mutable std::wstring m_lastError;

    mutable uint64_t m_generation = 1;
    mutable bool m_debtValid = false;
    mutable int64_t m_cachedDebt[6] = {0, 0, 0, 0, 0, 0};
    mutable bool m_statsValid = false;
    mutable JournalStats m_cachedStats;
    mutable uint64_t m_cacheGeneration = 0;
    mutable std::string m_cacheWitr;
    mutable bool m_cacheEnabled = false;
    mutable std::string m_cacheToday;
};
