// All user-facing text. To add a language: add an entry to Lang and one more Strings block, in the same order.
#pragma once

enum Lang { EN, AR, LANG_COUNT };

struct Strings {
    bool rtl;
    const wchar_t *otherLang;                       // label of the language button
    const wchar_t *on, *off, *failed;               // big status line
    const wchar_t *hintOn, *hintOff, *hintRetry, *hintBattery, *hintCancel;
    const wchar_t *countSleep, *countShut;          // wsprintf: seconds left
    const wchar_t *timeLeft;                        // wsprintf: h, m, s
    const wchar_t *stop, *stopManual, *stopApp, *stopQuiet;   // the last two: wsprintf with the app name
    const wchar_t *appWorking, *appQuiet;           // wsprintf: app name; app name, minutes, seconds
    const wchar_t *then, *thenOptions[3];           // same order as Then in main.cpp
    const wchar_t *stopAppMenu, *stopQuietMenu, *noApps;
    const wchar_t *durations[6];                    // same order as DURATIONS in main.cpp
    const wchar_t *screen, *lid, *battery, *autostart;
    const wchar_t *tipOn, *tipOff;
    const wchar_t *mTurnOn, *mTurnOff, *mOpen, *mQuit;
    const wchar_t *nHidden, *nTimeUp, *nAppClosed, *nAppDone, *nThenFailed,   // nAppClosed, nAppDone: wsprintf with the app name
                  *nBattery, *nLidFailed;
};

static const Strings STR[LANG_COUNT] = {
{
    false, L"عربي",
    L"Your PC is wide awake", L"Your PC can sleep", L"Windows said no",
    L"Click the eye to let it sleep", L"Click the eye to keep it awake", L"Click the eye to try again", L"Running on battery. Plug in the charger", L"Click the eye to cancel",
    L"Sleeping in %d", L"Shutting down in %d",
    L"%02d:%02d:%02d left",
    L"Stop", L"When I turn it off", L"When %s closes", L"When %s finishes",
    L"%s is working", L"%s has been quiet for %d:%02d",
    L"Then", { L"Let the PC sleep", L"Sleep right away", L"Shut down" },
    L"When an app closes", L"When an app finishes working (quiet for 5 min)", L"No open apps found",
    { L"After 30 minutes", L"After 1 hour", L"After 2 hours", L"After 4 hours", L"After 8 hours", L"After 12 hours" },
    L"Keep the screen on too", L"Stay on with lid closed (charging)", L"Stop at 20% battery", L"Start with Windows",
    L"Sahran: awake", L"Sahran: off",
    L"Turn on", L"Turn off", L"Open Sahran", L"Quit",
    L"Still on, down here by the clock. Right-click the eye to turn it off or quit.",
    L"Time is up", L"%s has closed", L"%s has finished", L"Windows refused. Your PC can sleep as usual.",
    L"Battery is at 20%. Your PC can sleep again.", L"Windows did not allow changing what the lid does.",
},
{
    true, L"English",
    L"جهازك سهران", L"جهازك ينام براحته", L"ويندوز رفض الطلب",
    L"دوس على العين عشان تسيبه ينام", L"دوس على العين عشان يفضل صاحي", L"دوس على العين وجرب تاني", L"إنت على البطارية، وصّل الشاحن", L"دوس على العين عشان تلغي",
    L"هينام بعد %d ثانية", L"هيقفل بعد %d ثانية",
    L"باقي %02d:%02d:%02d",
    L"يقف", L"لما أوقفه بنفسي", L"لما %s يقفل", L"لما %s يخلّص",
    L"%s شغال دلوقتي", L"%s هادي بقاله %d:%02d",
    L"وبعدها", { L"سيبه ينام في وقته", L"نيّمه على طول", L"اقفل الجهاز (شات داون)" },
    L"لما برنامج يقفل", L"لما برنامج يخلّص شغله (هادي 5 دقايق)", L"مفيش برامج مفتوحة",
    { L"بعد نص ساعة", L"بعد ساعة", L"بعد ساعتين", L"بعد 4 ساعات", L"بعد 8 ساعات", L"بعد 12 ساعة" },
    L"خلي الشاشة منورة كمان", L"كمّل والغطا مقفول (على الشاحن)", L"اقف عند 20% بطارية", L"اشتغل مع ويندوز",
    L"Sahran: سهران", L"Sahran: واقف",
    L"شغّله", L"وقّفه", L"افتح سهران", L"اقفل خالص",
    L"لسه شغال هنا جنب الساعة. كليك يمين على العين عشان توقفه أو تقفله.",
    L"الوقت خلص", L"%s قفل", L"%s خلّص شغله", L"ويندوز رفض. جهازك هينام في وقته العادي.",
    L"البطارية وصلت 20%. جهازك يقدر ينام دلوقتي.", L"ويندوز ماسمحش بتغيير إعداد الغطا.",
},
};
