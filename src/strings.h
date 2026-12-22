// All user-facing text. To add a language: add an entry to Lang and one more Strings block, in the same order.
#pragma once

enum Lang { EN, AR, LANG_COUNT };

struct Strings {
    bool rtl;
    const wchar_t *otherLang;                       // label of the language button
    const wchar_t *on, *off, *failed;               // big status line
    const wchar_t *hintOn, *hintOff, *hintRetry, *hintBattery;
    const wchar_t *timeLeft;                        // wsprintf: h, m, s
    const wchar_t *stop, *stopManual, *stopApp;     // stopApp: wsprintf with the app name
    const wchar_t *stopAppMenu, *noApps;
    const wchar_t *durations[6];                    // same order as DURATIONS in main.cpp
    const wchar_t *screen, *lid, *battery, *autostart;
    const wchar_t *tipOn, *tipOff;
    const wchar_t *mTurnOn, *mTurnOff, *mOpen, *mQuit;
    const wchar_t *nHidden, *nTimeUp, *nAppClosed, *nBattery, *nLidFailed;
};

static const Strings STR[LANG_COUNT] = {
{
    false, L"عربي",
    L"Your PC is wide awake", L"Your PC can sleep", L"Windows said no",
    L"Click the eye to let it sleep", L"Click the eye to keep it awake", L"Click the eye to try again", L"Running on battery. Plug in the charger",
    L"%02d:%02d:%02d left",
    L"Stop", L"When I turn it off", L"When %s closes",
    L"When an app closes", L"No open apps found",
    { L"After 30 minutes", L"After 1 hour", L"After 2 hours", L"After 4 hours", L"After 8 hours", L"After 12 hours" },
    L"Keep the screen on too", L"Stay on with lid closed (charging)", L"Stop at 20% battery", L"Start with Windows",
    L"Sahran: awake", L"Sahran: off",
    L"Turn on", L"Turn off", L"Open Sahran", L"Quit",
    L"Still on, down here by the clock. Right-click the eye to turn it off or quit.",
    L"Time is up. Your PC can sleep again.", L"The app you were waiting for has closed. Your PC can sleep again.",
    L"Battery is at 20%. Your PC can sleep again.", L"Windows did not allow changing what the lid does.",
},
{
    true, L"English",
    L"جهازك سهران", L"جهازك ينام براحته", L"ويندوز رفض الطلب",
    L"دوس على العين عشان تسيبه ينام", L"دوس على العين عشان يفضل صاحي", L"دوس على العين وجرب تاني", L"إنت على البطارية، وصّل الشاحن",
    L"باقي %02d:%02d:%02d",
    L"يقف", L"لما أوقفه بنفسي", L"لما %s يقفل",
    L"لما برنامج يقفل", L"مفيش برامج مفتوحة",
    { L"بعد نص ساعة", L"بعد ساعة", L"بعد ساعتين", L"بعد 4 ساعات", L"بعد 8 ساعات", L"بعد 12 ساعة" },
    L"خلي الشاشة منورة كمان", L"كمّل والغطا مقفول (على الشاحن)", L"اقف عند 20% بطارية", L"اشتغل مع ويندوز",
    L"Sahran: سهران", L"Sahran: واقف",
    L"شغّله", L"وقّفه", L"افتح سهران", L"اقفل خالص",
    L"لسه شغال هنا جنب الساعة. كليك يمين على العين عشان توقفه أو تقفله.",
    L"الوقت خلص. جهازك يقدر ينام دلوقتي.", L"البرنامج اللي مستنيه قفل. جهازك يقدر ينام دلوقتي.",
    L"البطارية وصلت 20%. جهازك يقدر ينام دلوقتي.", L"ويندوز ماسمحش بتغيير إعداد الغطا.",
},
};
