#include "../src/cities.h"
#include "../src/engine.h"
#include "../src/hijri_ru.h"
#include "../src/journal.h"
#include "../src/json.h"
#include "../src/localize.h"
#include "../src/settings.h"
#include "../src/util.h"

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace {

int g_failed = 0;
int g_passed = 0;

void check(bool condition, const char *expression, const char *file, int line) {
    if (condition) {
        ++g_passed;
    } else {
        ++g_failed;
        std::printf("FAIL %s:%d: %s\n", file, line, expression);
    }
}

#define CHECK(expr) check((expr), #expr, __FILE__, __LINE__)

int64_t localEpoch(const AppSettings &s, int year, int month, int day, int hour,
                   int minute) {
    return epochFromCivil(CivilDate{year, month, day}, hour, minute, 0,
                          s.effectiveOffset());
}

std::wstring tempPath(const wchar_t *name) {
    wchar_t dir[MAX_PATH * 2];
    DWORD size = GetTempPathW(static_cast<DWORD>(std::size(dir)), dir);
    std::wstring base(dir, size);
    if (!base.empty() && base.back() != L'\\' && base.back() != L'/') {
        base += L"\\";
    }
    base += L"salaat-journal-tests-";
    base += std::to_wstring(GetCurrentProcessId());
    ensureDirectory(base);
    return base + L"\\" + name;
}

const JournalEntry *findPrayer(const std::vector<JournalEntry> &entries,
                               const std::string &prayer) {
    for (const JournalEntry &entry : entries) {
        if (!entry.qada && entry.prayer == prayer) return &entry;
    }
    return nullptr;
}

void testUtilAndJson() {
    CivilDate date = civilFromDays(daysFromCivil(2026, 12, 16));
    CHECK(date.year == 2026 && date.month == 12 && date.day == 16);
    CHECK(isoDate(date) == "2026-12-16");
    CivilDate parsed{};
    CHECK(parseIsoDate("2026-12-16", parsed));
    CHECK(compareDates(date, parsed) == 0);
    CHECK(parseIsoDate("2026-02-30", parsed) == false);
    CivilDate next = addDays(date, 16);
    CHECK(isoDate(next) == "2027-01-01");

    AppSettings s;
    int64_t epoch = localEpoch(s, 2026, 12, 16, 12, 30);
    CHECK(isoLocalDateTime(epoch, s.effectiveOffset()) == "2026-12-16T12:30:00");
    CivilTime time = timeFromEpochLocal(epoch, s.effectiveOffset());
    CHECK(time.hour == 12 && time.minute == 30);
    CivilDate localDate = civilFromEpochLocal(epoch, s.effectiveOffset());
    CHECK(localDate.year == 2026 && localDate.month == 12 && localDate.day == 16);

    Json root = Json::parse(
        "{\"version\":1,\"name\":\"\\u0424\\u0430\\u0434\\u0436\\u0440\","
        "\"list\":[1,2,3],\"ok\":true,\"num\":12.5}");
    CHECK(root.isObject());
    CHECK(root.get("version").asInt() == 1);
    CHECK(root.get("name").asString() == "Фаджр");
    CHECK(root.get("list").array().size() == 3);
    CHECK(root.get("ok").asBool());
    CHECK(root.get("num").asDouble() == 12.5);
    std::string dumped = root.dump(0);
    Json reparsed = Json::parse(dumped);
    CHECK(reparsed.get("name").asString() == "Фаджр");
    std::string error;
    CHECK(Json::parse("{broken", &error).isNull());
    CHECK(!error.empty());
}

void testSettingsRoundTrip() {
    AppSettings s;
    s.city = "Казань";
    s.latitude = 55.7961;
    s.longitude = 49.1082;
    s.timezone = 3.0;
    s.dst = 0;
    s.method = 3;
    s.mathhab = 2;
    s.dhuhrMinutes = 2;
    s.maghribMinutes = 3;
    s.adjust[0] = -1.5;
    s.witr = true;
    s.autoConfirm = true;
    s.historyDays = 90;
    s.qadaReminder = 7;
    s.notifyDelayMinutes = 7;
    s.notifyOnStartup = false;
    s.autostart = true;
    s.startMinimized = true;
    s.language = "en";

    Json json = settingsToJson(s);
    AppSettings loaded;
    settingsFromJson(json, loaded);
    CHECK(loaded.city == "Казань");
    CHECK(loaded.latitude == 55.7961);
    CHECK(loaded.longitude == 49.1082);
    CHECK(loaded.method == 3);
    CHECK(loaded.mathhab == 2);
    CHECK(loaded.dhuhrMinutes == 2);
    CHECK(loaded.maghribMinutes == 3);
    CHECK(loaded.adjust[0] == -1.5);
    CHECK(loaded.witr == true);
    CHECK(loaded.autoConfirm == true);
    CHECK(loaded.historyDays == 90);
    CHECK(loaded.qadaReminder == 7);
    CHECK(loaded.notifyDelayMinutes == 7);
    CHECK(loaded.notifyOnStartup == false);
    CHECK(loaded.autostart == true);
    CHECK(loaded.startMinimized == true);
    CHECK(loaded.language == "en");
}

void testSettingsWindowState() {
    AppSettings s;
    s.nearestLat = 51.25;
    s.closeToTray = false;
    s.windowSaved = true;
    s.windowX = 120;
    s.windowY = 80;
    s.windowW = 1111;
    s.windowH = 777;
    s.windowMaximized = true;
    s.activeTab = 2;
    const std::wstring path = tempPath(L"settings-window.json");
    CHECK(s.save(path));

    AppSettings loaded;
    CHECK(loaded.load(path));
    CHECK(loaded.nearestLat == 51.25);
    CHECK(loaded.closeToTray == false);
    CHECK(loaded.windowSaved == true);
    CHECK(loaded.windowX == 120 && loaded.windowY == 80);
    CHECK(loaded.windowW == 1111 && loaded.windowH == 777);
    CHECK(loaded.windowMaximized == true);
    CHECK(loaded.activeTab == 2);
    DeleteFileW(path.c_str());

    // Out-of-range values are clamped on load.
    const std::wstring clampPath = tempPath(L"settings-clamp.json");
    CHECK(writeFileAtomicUtf8(
        clampPath,
        "{\"active_tab\":9,\"window_w\":10,\"window_h\":10}"));
    AppSettings clamped;
    CHECK(clamped.load(clampPath));
    CHECK(clamped.activeTab == 2);
    CHECK(clamped.windowW == 920 && clamped.windowH == 520);
    CHECK(clamped.windowSaved == false);
    DeleteFileW(clampPath.c_str());
}

void testHijri() {
    CivilDate date{2026, 12, 19};
    CHECK(formatDateRu(date) == L"19.12.2026");
    CHECK(formatLongDateRu(date) == L"Суббота, 19 декабря 2026");
    std::wstring hijri = formatHijriRu(date);
    CHECK(!hijri.empty());
    CHECK(hijri.find(L"1448") != std::wstring::npos);
    CHECK(hijri.find(L"г. х.") != std::wstring::npos);
    CHECK(hijri.find(L"Раджаб") != std::wstring::npos);
}

void testCities() {
    clearCityCache();
    const std::vector<City> &cities = allCities();
    CHECK(cities.size() > 5000);
    std::vector<const City *> found;
    searchCities("makkah saudi", found);
    CHECK(!found.empty());
    bool foundMakkah = false;
    for (const City *city : found) {
        if (city->name == "Makkah" && city->country == "Saudi Arabia") {
            foundMakkah = true;
            CHECK(city->latitude > 21.4 && city->latitude < 21.45);
            CHECK(city->longitude > 39.8 && city->longitude < 39.85);
            CHECK(city->timezone == 3.0);
            CHECK(city->dst == 0);
            const City *byLabel = findCityByLabel(city->label());
            CHECK(byLabel == city);
        }
    }
    CHECK(foundMakkah);
    searchCities("египет", found);
    CHECK(found.empty());  // the embedded database is English
    searchCities("cairo egypt", found);
    CHECK(found.size() >= 2);
    bool foundCairo = false;
    for (const City *city : found) {
        if (city->name == "Cairo | Al Qahirah" && city->country == "Egypt") {
            foundCairo = true;
            CHECK(city->latitude > 30.05 && city->latitude < 30.07);
            CHECK(city->longitude > 31.25 && city->longitude < 31.27);
            CHECK(city->timezone == 2.0);
            CHECK(city->dst == 1);
        }
    }
    CHECK(foundCairo);
}

void testLocalizationAndDelay(SalaatEngine &engine) {
    setUiLanguage("en");
    CHECK(tr(L"Да", L"Yes") == L"Yes");
    CHECK(prayerName(0) == L"Fajr");
    CHECK(statusLabel("confirmed") == L"Confirmed");
    CivilDate date{2026, 12, 19};
    CHECK(formatLongDate(date) == L"Saturday, 19 December 2026");
    std::wstring hijriEn = formatHijri(date);
    CHECK(hijriEn.find(L"1448") != std::wstring::npos);
    CHECK(hijriEn.find(L" AH") != std::wstring::npos);

    setUiLanguage("ru");
    CHECK(tr(L"Да", L"Yes") == L"Да");
    CHECK(prayerName(0) == L"Фаджр");
    CHECK(statusLabel("confirmed") == L"Подтверждено");
    CHECK(formatLongDate(date) == L"Суббота, 19 декабря 2026");

    AppSettings s;
    s.city = "Makkah";
    s.notify = true;
    s.enabled = true;
    s.notifyDelayMinutes = 5;
    const std::wstring tracker = tempPath(L"tracker-delay.json");
    DeleteFileW(tracker.c_str());
    int64_t now = localEpoch(s, 2026, 12, 16, 18, 0);
    Journal journal(&s, &engine);
    journal.setStoragePath(tracker);
    journal.setNowProvider([&now] { return now; });
    CHECK(journal.tick());
    const JournalEntry *maghrib =
        findPrayer(journal.entriesFor(CivilDate{2026, 12, 16}), "maghrib");
    CHECK(maghrib != nullptr);
    if (maghrib) {
        CHECK(maghrib->deadline - maghrib->start > 600);
        now = maghrib->start + 299;
        CHECK(journal.activeReminder().id.empty());
        now = maghrib->start + 300;
        CHECK(journal.activeReminder().prayer == "maghrib");
        s.notifyDelayMinutes = 0;
        now = maghrib->start;
        CHECK(journal.activeReminder().prayer == "maghrib");
    }
    DeleteFileW(tracker.c_str());
}

void testEngine(SalaatEngine &engine) {
    AppSettings s;
    s.latitude = 21.423333;
    s.longitude = 39.823333;
    s.timezone = 3.0;
    s.method = 6;
    s.round = 2;
    s.mathhab = 1;
    s.fajrAngle = 18.5;
    s.ishaaAngle = 18.0;

    PrayerTimesDay day = engine.calculate(s, CivilDate{2026, 12, 16});
    for (int i = 0; i < 6; ++i) CHECK(day.valid[i]);
    CHECK(day.hour[0] == 5 && day.minute[0] == 28);
    CHECK(day.hour[1] == 6 && day.minute[1] == 49);
    CHECK(day.hour[2] == 12 && day.minute[2] == 15);
    CHECK(day.hour[3] == 15 && day.minute[3] == 19);
    CHECK(day.hour[4] == 17 && day.minute[4] == 40);
    CHECK(day.hour[5] == 19 && day.minute[5] == 10);

    // Qibla: clockwise from true north in [0, 360).
    AppSettings cairo;
    cairo.latitude = 30.0444;
    cairo.longitude = 31.2357;
    double cairoQibla = engine.qiblaDegrees(cairo);
    CHECK(cairoQibla > 130.0 && cairoQibla < 142.0);
    AppSettings jakarta;
    jakarta.latitude = -6.2088;
    jakarta.longitude = 106.8456;
    double jakartaQibla = engine.qiblaDegrees(jakarta);
    CHECK(jakartaQibla > 290.0 && jakartaQibla < 300.0);
}

void testRescheduleOnLocationChange(SalaatEngine &engine) {
    AppSettings s;
    s.city = "Makkah";
    s.latitude = 21.423333;
    s.longitude = 39.823333;
    s.timezone = 3.0;
    s.dst = 0;
    s.method = 6;
    s.round = 2;
    s.mathhab = 1;
    s.witr = false;
    s.notify = true;

    const std::wstring tracker = tempPath(L"tracker-reschedule.json");
    DeleteFileW(tracker.c_str());
    int64_t now = localEpoch(s, 2026, 12, 19, 12, 30);
    Journal journal(&s, &engine);
    journal.setStoragePath(tracker);
    journal.setNowProvider([&now] { return now; });
    CHECK(journal.tick());

    std::vector<JournalEntry> entries =
        journal.entriesFor(CivilDate{2026, 12, 19});
    const JournalEntry *fajr = findPrayer(entries, "fajr");
    const JournalEntry *dhuhr = findPrayer(entries, "dhuhr");
    CHECK(fajr != nullptr && dhuhr != nullptr);
    if (!fajr || !dhuhr) return;
    CHECK(formatTimeHM(fajr->start, s.effectiveOffset()) == L"05:30");
    CHECK(journal.confirm(dhuhr->id));

    // Choosing another city must recalculate entries already created for today
    // instead of keeping the previous city's UTC instants.
    s.city = "Palembang | (ID25)";
    s.latitude = -2.9055;
    s.longitude = 104.7612;
    s.timezone = 7.0;
    s.dst = 0;
    CHECK(journal.tick());
    entries = journal.entriesFor(CivilDate{2026, 12, 19});
    fajr = findPrayer(entries, "fajr");
    dhuhr = findPrayer(entries, "dhuhr");
    CHECK(fajr != nullptr && dhuhr != nullptr);
    if (!fajr || !dhuhr) return;
    CHECK(formatTimeHM(fajr->start, s.effectiveOffset()) == L"04:30");
    CHECK(formatTimeHM(dhuhr->start, s.effectiveOffset()) == L"11:57");
    CHECK(fajr->scheduled == "2026-12-19T04:30:00");
    CHECK(dhuhr->status == "confirmed");
    int fajrCount = 0;
    for (const JournalEntry &entry : entries) {
        if (!entry.qada && entry.prayer == "fajr") ++fajrCount;
    }
    CHECK(fajrCount == 1);
    DeleteFileW(tracker.c_str());
}

void testJournalHistoryAndStats(SalaatEngine &engine) {
    AppSettings s;
    s.city = "Makkah";
    s.latitude = 21.423333;
    s.longitude = 39.823333;
    s.timezone = 3.0;
    s.method = 6;
    s.round = 2;
    s.mathhab = 1;
    s.witr = false;
    s.notify = true;

    const std::wstring tracker = tempPath(L"tracker-stats.json");
    DeleteFileW(tracker.c_str());
    int64_t now = localEpoch(s, 2026, 12, 16, 12, 30);
    Journal journal(&s, &engine);
    journal.setStoragePath(tracker);
    journal.setNowProvider([&now] { return now; });
    CHECK(journal.tick());

    std::vector<JournalEntry> all = journal.history();
    CHECK(all.size() == 5);
    bool hasPending = false;
    for (const JournalEntry &entry : all) {
        if (entry.pending()) hasPending = true;
    }
    CHECK(hasPending);
    // Russian search covers prayer names, status labels and dates.
    CHECK(journal.history("зухр").size() == 1);
    CHECK(journal.history("ОЖИДАЕТ").size() == 4);
    CHECK(journal.history("16.12.2026").size() == 5);
    CHECK(journal.history("просрочено").size() == 1);

    JournalStats stats = journal.statistics();
    CHECK(stats.totalEntries == 5);
    CHECK(stats.scheduledTotal == 5);
    CHECK(stats.pending == 4);
    CHECK(stats.missed == 1);
    CHECK(stats.totalQada == 1);
    CHECK(stats.prayerMissed[0] == 1);
    CHECK(stats.perfectDays == 0);

    std::vector<JournalEntry> today = journal.entriesFor(CivilDate{2026, 12, 16});
    const JournalEntry *fajr = findPrayer(today, "fajr");
    CHECK(fajr != nullptr);
    if (fajr) {
        // "Восполнить" changes the missed entry itself to made-up instead of
        // creating a separate qada record.
        CHECK(journal.markMadeUp(fajr->id));
        const JournalEntry madeUp = journal.entry(fajr->id);
        CHECK(madeUp.status == "made-up");
        CHECK(!madeUp.qada);
        CHECK(!madeUp.confirmedAt.empty());
        CHECK(!journal.markMadeUp(fajr->id));
        stats = journal.statistics();
        CHECK(stats.missed == 0);
        CHECK(stats.madeUp == 1);
        CHECK(stats.qadaEntries == 0);
        CHECK(stats.totalQada == 0);
        CHECK(stats.prayerMissed[0] == 0);
        CHECK(stats.prayerDone[0] == 1);
    }
    const JournalEntry *dhuhr = findPrayer(today, "dhuhr");
    CHECK(dhuhr != nullptr);
    if (dhuhr) CHECK(journal.confirm(dhuhr->id));
    stats = journal.statistics();
    CHECK(stats.confirmed == 1);
    CHECK(stats.pending == 3);
    CHECK(stats.prayerDone[1] == 1);

    // Add several qada entries at once.
    CHECK(journal.addQada("fajr", CivilDate{2026, 12, 15}, "када-пачка", 3));
    CHECK(journal.qadaDebt(0) == 0);  // clamped at zero
    stats = journal.statistics();
    CHECK(stats.qadaEntries == 3);
    CHECK(stats.prayerQada[0] == 3);
    CHECK(journal.history("када").size() == 3);

    DeleteFileW(tracker.c_str());
}

void testJournal(SalaatEngine &engine) {
    AppSettings s;
    s.city = "Makkah";
    s.latitude = 21.423333;
    s.longitude = 39.823333;
    s.timezone = 3.0;
    s.dst = 0;
    s.method = 6;
    s.round = 2;
    s.mathhab = 1;
    s.witr = true;
    s.historyDays = 365;
    s.notify = true;

    const std::wstring tracker = tempPath(L"tracker.json");
    DeleteFileW(tracker.c_str());
    const std::wstring csv = tempPath(L"export.csv");
    DeleteFileW(csv.c_str());

    int64_t now = localEpoch(s, 2026, 12, 16, 12, 30);
    Journal journal(&s, &engine);
    journal.setStoragePath(tracker);
    journal.setNowProvider([&now] { return now; });
    CHECK(journal.tick());

    CivilDate today = todayCivil(now, s.effectiveOffset());
    CHECK(isoDate(today) == "2026-12-16");
    std::vector<JournalEntry> entries = journal.entriesFor(today);
    CHECK(entries.size() == 6);
    const JournalEntry *fajr = findPrayer(entries, "fajr");
    const JournalEntry *dhuhr = findPrayer(entries, "dhuhr");
    const JournalEntry *asr = findPrayer(entries, "asr");
    const JournalEntry *maghrib = findPrayer(entries, "maghrib");
    const JournalEntry *isha = findPrayer(entries, "isha");
    const JournalEntry *witr = findPrayer(entries, "witr");
    CHECK(fajr && dhuhr && asr && maghrib && isha && witr);
    if (!fajr || !dhuhr || !asr || !maghrib || !isha || !witr) return;

    // At 12:30 local Fajr has passed, Dhuhr is open, later prayers pending.
    CHECK(fajr->status == "missed");
    CHECK(dhuhr->status == "pending");
    CHECK(asr->status == "pending");
    CHECK(dhuhr->start < dhuhr->deadline);
    // Dhuhr window is Dhuhr -> Asr; Asr window is Asr -> Maghrib.
    CHECK(dhuhr->deadline == asr->start);
    CHECK(asr->deadline == maghrib->start);
    CHECK(maghrib->deadline == isha->start);
    CHECK(isha->deadline > isha->start);
    CHECK(witr->start > maghrib->start && witr->start < isha->deadline);
    CHECK(witr->deadline == isha->deadline);
    CHECK(journal.isConfirmable(*dhuhr));
    CHECK(!journal.isConfirmable(*fajr));

    // Confirm Dhuhr.
    CHECK(journal.confirm(dhuhr->id));
    CHECK(journal.entry(dhuhr->id).status == "confirmed");
    CHECK(!journal.entry(dhuhr->id).confirmedAt.empty());

    // Skip Asr after its start.
    now = localEpoch(s, 2026, 12, 16, 16, 0);
    CHECK(journal.tick() == false);
    CHECK(journal.skip(asr->id));
    CHECK(journal.entry(asr->id).status == "skipped");
    CHECK(!journal.confirm(asr->id));

    // Active reminder should be Maghrib at 18:00.
    now = localEpoch(s, 2026, 12, 16, 18, 0);
    JournalEntry active = journal.activeReminder();
    CHECK(active.prayer == "maghrib");

    // Reload from disk and compare.
    Journal reloaded(&s, &engine);
    reloaded.setStoragePath(tracker);
    reloaded.setNowProvider([&now] { return now; });
    CHECK(reloaded.load());
    CHECK(reloaded.entry(dhuhr->id).status == "confirmed");
    CHECK(reloaded.entry(asr->id).status == "skipped");
    CHECK(reloaded.qadaDebt(0) == 1);  // missed Fajr

    // Advance to next morning; previous-day pending/get missed.
    now = localEpoch(s, 2026, 12, 17, 8, 0);
    CHECK(reloaded.tick());
    CHECK(reloaded.entry(maghrib->id).status == "missed");
    CHECK(reloaded.entry(isha->id).status == "missed");
    CHECK(reloaded.entry(witr->id).status == "missed");
    CHECK(reloaded.entry(dhuhr->id).status == "confirmed");
    CHECK(reloaded.entry(asr->id).status == "skipped");
    CHECK(reloaded.qadaDebt(0) == 2);  // 16 Dec Fajr + 17 Dec Fajr
    CHECK(reloaded.qadaDebt(3) == 1);
    CHECK(reloaded.qadaDebt(4) == 1);
    CHECK(reloaded.qadaDebt(5) == 1);
    CHECK(reloaded.qadaDebt(2) == 0);  // skipped is not debt

    // Made-up (qada) record reduces the debt and persists qada=true.
    CivilDate qadaDate{2026, 12, 15};
    CHECK(reloaded.addQada("fajr", qadaDate, "восполнен"));
    CHECK(reloaded.qadaDebt(0) == 1);

    // History and CSV export.
    std::vector<JournalEntry> history = reloaded.history();
    CHECK(!history.empty());
    CHECK(!history[0].pending());
    CHECK(reloaded.history("восполнен").size() == 1);
    CHECK(reloaded.exportCsv(csv));
    std::string csvText;
    CHECK(readFileUtf8(csv, csvText));
    CHECK(csvText.rfind("\xEF\xBB\xBF", 0) == 0);
    CHECK(csvText.find("Date,Prayer,Status") != std::string::npos);
    CHECK(csvText.find("Note") == std::string::npos);
    CHECK(csvText.find("\"2026-12-15\",\"Фаджр\"") != std::string::npos);

    // Validate on-disk Namaz-compatible schema.
    std::string trackerText;
    CHECK(readFileUtf8(tracker, trackerText));
    Json root = Json::parse(trackerText);
    CHECK(root.get("version").asInt() == 1);
    CHECK(root.get("days").isObject());
    CHECK(root.get("qada").isObject());
    CHECK(root.get("settings").isObject());
    CHECK(root.get("last_day").asString() == "2026-12-17");
    const Json &dayList = root.get("days").get("2026-12-16");
    CHECK(dayList.isArray() && dayList.array().size() == 6);
    if (!dayList.array().empty()) {
        const Json &item = dayList.array()[0];
        CHECK(item.get("id").isString());
        CHECK(item.get("prayer").isString());
        CHECK(item.get("date").isString());
        CHECK(item.get("start_epoch").isNumber());
        CHECK(item.get("notify_epoch").isNumber());
        CHECK(item.get("deadline_epoch").isNumber());
        CHECK(item.get("status").isString());
        CHECK(item.get("qada").isBool());
    }

    // Prune folds missed entries into baseline; qada entries stay accounted.
    reloaded.removeEntry(dhuhr->id);  // optional edit/remove sanity
    CHECK(reloaded.entry(dhuhr->id).id.empty());
    reloaded.setInitialQada(0, 1);
    CHECK(reloaded.qadaDebt(0) == 2);  // baseline 1 + 2 missed - 1 qada
    s.historyDays = 1;
    CHECK(reloaded.pruneHistory());
    CHECK(reloaded.qadaDebt(0) == 2);  // folded into baseline without change

    // Loading a foreign Namaz v1 tracker with a pre-existing day.
    const std::wstring compatPath = tempPath(L"compat.json");
    std::string compat =
        "{\"version\":1,\"settings\":{},\"qada\":{\"fajr\":2,"
        "\"dhuhr\":0,\"asr\":0,\"maghrib\":0,\"isha\":0,\"witr\":0},"
        "\"days\":{\"2026-12-17\":[{\"id\":\"legacy-1\",\"prayer\":\"fajr\","
        "\"date\":\"2026-12-17\",\"scheduled\":\"2026-12-17T05:28:00\","
        "\"start_epoch\":100,\"notify_epoch\":100,\"deadline_epoch\":200,"
        "\"status\":\"confirmed\",\"confirmed_at\":\"2026-12-17T06:00:00\","
        "\"note\":\"legacy\",\"qada\":false,\"notified\":true}]},"
        "\"last_day\":\"2026-12-17\"}";
    CHECK(writeFileAtomicUtf8(compatPath, compat));
    Journal compatJournal(&s, &engine);
    compatJournal.setStoragePath(compatPath);
    compatJournal.setNowProvider([&now] { return now; });
    CHECK(compatJournal.load());
    JournalEntry legacy = compatJournal.entry("legacy-1");
    CHECK(legacy.status == "confirmed");
    CHECK(legacy.note == "legacy");
    CHECK(compatJournal.qadaDebt(0) == 2);
    // Existing Fajr entry is not duplicated when ticking the same day.
    compatJournal.tick();
    std::vector<JournalEntry> compatEntries =
        compatJournal.entriesFor(CivilDate{2026, 12, 17});
    int fajrCount = 0;
    for (const JournalEntry &entry : compatEntries) {
        if (!entry.qada && entry.prayer == "fajr") ++fajrCount;
    }
    CHECK(fajrCount == 1);

    DeleteFileW(tracker.c_str());
    DeleteFileW(csv.c_str());
    DeleteFileW(compatPath.c_str());
}

}  // namespace

int main() {
    std::printf("Salaat Journal tests\n");
    testUtilAndJson();
    testSettingsRoundTrip();
    testSettingsWindowState();
    testHijri();
    testCities();

    SalaatEngine engine;
    std::wstring error;
    std::wstring dll = SalaatEngine::findDllPath();
    if (!engine.load(dll, &error)) {
        std::printf("FAIL engine load: %s\n",
                    error.empty() ? "SalaatTime.dll not found" : utf8(error).c_str());
        ++g_failed;
    } else {
        std::printf("Loaded engine: %s\n", utf8(dll).c_str());
        testEngine(engine);
        testLocalizationAndDelay(engine);
        testJournal(engine);
        testRescheduleOnLocationChange(engine);
        testJournalHistoryAndStats(engine);
    }

    std::printf("%d passed, %d failed\n", g_passed, g_failed);
    return g_failed == 0 ? 0 : 1;
}
