#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "engine.h"
#include "settings.h"
#include "util.h"

struct JournalEntry {
    std::string id;
    std::string prayer;
    std::string date;       // ISO date of the night/day the prayer belongs to
    std::string scheduled;  // ISO local snapshot, never rewritten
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

    bool load();
    bool save();
    void reset();
    void ensureToday();
    bool tick();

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
    void setInitialQada(int index, int64_t value);
    int64_t qadaDebt(int index) const;

private:
    PrayerDay timesFor(const CivilDate &date) const;
    bool ensureDay(const CivilDate &date, int64_t now);
    bool pruneHistoryInternal();
    std::vector<JournalEntry> *dayList(const CivilDate &date);
    JournalEntry *find(const std::string &id);
    const JournalEntry *find(const std::string &id) const;
    std::string localIso(int64_t epoch) const;

    AppSettings *m_settings;
    SalaatEngine *m_engine;
    std::function<int64_t()> m_now;
    std::wstring m_path;
    int64_t m_qada[6] = {0, 0, 0, 0, 0, 0};
    std::map<std::string, std::vector<JournalEntry>> m_days;
    std::string m_lastDay;
};
