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
    const wchar_t *appWorking, *appChecking, *appOpen, *appQuiet;           // wsprintf: app name; app name, minutes, seconds
    const wchar_t *stopDownloads, *stopAgent, *agentSub, *quietSub, *closeSub, *stopTime, *connect, *connectHelp;
    const wchar_t *downloadsLeft, *downloadsDone, *downloadsNone;   // the first: wsprintf with a count
    const wchar_t *agentWorking, *agentDone, *agentNone;            // wsprintf: count; seconds to wait
    const wchar_t *last, *mHistory, *nDownloads, *nAgent;
    const wchar_t *then, *thenOptions[3];           // same order as Then in main.cpp
    const wchar_t *stopAppMenu, *stopQuietMenu, *noApps;
    const wchar_t *durations[7];                    // same order as DURATIONS in main.cpp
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
    L"%s is working", L"Checking what %s is doing...", L"Waiting for %s to close", L"%s has been quiet for %d:%02d",
    L"When downloads finish", L"When an AI agent finishes", L"Claude Code, Codex and others", L"Quiet for 5 minutes, window open or not", L"Seconds after you close its window", L"After a set time", L"Connect Claude Code or Codex...",
    L"A setup request has been copied.\n\n1. Open Claude Code or Codex and paste it (Ctrl+V).\n2. Let the agent add the setting, and approve it if asked.\n\nYou only do this once for each. After that, Sahran knows when the agent starts and finishes.",
    L"Downloads left: %d", L"Downloads finished", L"Waiting for a download to start",
    L"Agents working: %d", L"Agent finished. Waiting %d s in case it goes on", L"Waiting to hear from an agent",
    L"Last stop", L"History", L"Downloads finished", L"Agent finished",
    L"Then", { L"Let the PC sleep", L"Sleep right away", L"Shut down" },
    L"When an app closes", L"When an app finishes working", L"No open apps found",
    { L"After 1 minute, to try it", L"After 30 minutes", L"After 1 hour", L"After 2 hours", L"After 4 hours", L"After 8 hours", L"After 12 hours" },
    L"Keep the screen on too", L"Stay on with lid closed (charging)", L"Stop at 20% battery", L"Open with Windows, switched off",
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
    L"%s شغال دلوقتي", L"بشوف %s بيعمل إيه...", L"مستني %s يقفل", L"%s هادي بقاله %d:%02d",
    L"لما التحميلات تخلص", L"لما الإيجنت يخلّص", L"Claude Code وCodex وغيرهم", L"هدي 5 دقايق، والشباك مفتوح عادي", L"أول ما تقفل شباكه بثواني", L"بعد وقت معين", L"وصّل Claude Code أو Codex...",
    L"نسختلك رسالة جاهزة.\n\n1. افتح Claude Code أو Codex والصقها (Ctrl+V).\n2. سيب الإيجنت يضيف الإعداد، ووافق لو سألك.\n\nبتعملها مرة واحدة بس لكل واحد. بعدها سهران هيعرف الإيجنت بدأ إمتى وخلّص إمتى.",
    L"فاضل %d تحميل", L"التحميلات خلصت", L"مستني تحميل يبدأ",
    L"إيجنت شغال: %d", L"الإيجنت خلّص. مستني %d ثانية لو هيكمّل", L"مستني إشارة من الإيجنت",
    L"آخر مرة وقف", L"السجل", L"التحميلات خلصت", L"الإيجنت خلّص",
    L"وبعدها", { L"سيبه ينام في وقته", L"نيّمه على طول", L"اقفل الجهاز (شات داون)" },
    L"لما برنامج يقفل", L"لما برنامج يخلّص شغله", L"مفيش برامج مفتوحة",
    { L"بعد دقيقة، للتجربة", L"بعد نص ساعة", L"بعد ساعة", L"بعد ساعتين", L"بعد 4 ساعات", L"بعد 8 ساعات", L"بعد 12 ساعة" },
    L"خلي الشاشة منورة كمان", L"كمّل والغطا مقفول (على الشاحن)", L"اقف عند 20% بطارية", L"افتح مع ويندوز وإنت واقف",
    L"Sahran: سهران", L"Sahran: واقف",
    L"شغّله", L"وقّفه", L"افتح سهران", L"اقفل خالص",
    L"لسه شغال هنا جنب الساعة. كليك يمين على العين عشان توقفه أو تقفله.",
    L"الوقت خلص", L"%s قفل", L"%s خلّص شغله", L"ويندوز رفض. جهازك هينام في وقته العادي.",
    L"البطارية وصلت 20%. جهازك يقدر ينام دلوقتي.", L"ويندوز ماسمحش بتغيير إعداد الغطا.",
},
};

// Copied for the user to paste into their agent. {JSONPATH} is where Sahran.exe is, escaped for JSON.
static const wchar_t* AGENT_PROMPT =
    L"Please connect yourself to Sahran, a small Windows app that keeps this PC awake while you work. It needs to be told when you start and finish a turn, through your hooks.\r\n\r\n"
    L"Edit only your own user-level file, keep everything already in it, add to existing hook lists instead of replacing them, and don't add the same hook twice. If an older Sahran hook points to a different path, update it.\r\n\r\n"
    L"If you are Claude Code: in %USERPROFILE%\\.claude\\settings.json, under \"hooks\":\r\n"
    L"- UserPromptSubmit gets: {\"hooks\":[{\"type\":\"command\",\"command\":\"{JSONPATH}\",\"args\":[\"--agent-start\"],\"timeout\":10}]}\r\n"
    L"- Stop, StopFailure, Interrupt and SessionEnd each get: {\"hooks\":[{\"type\":\"command\",\"command\":\"{JSONPATH}\",\"args\":[\"--agent-done\"],\"timeout\":10}]}\r\n\r\n"
    L"If you are Codex: in %USERPROFILE%\\.codex\\hooks.json, under \"hooks\" (or the same thing as [hooks] tables in config.toml, if that is where my hooks already are):\r\n"
    L"- UserPromptSubmit gets: {\"hooks\":[{\"type\":\"command\",\"command\":\"cmd.exe /d /c \\\"{JSONPATH}\\\" --agent-start\",\"timeout\":10}]}\r\n"
    L"- Stop and SessionEnd get the same with --agent-done and \"timeout\":10; Interrupt gets it with \"timeout\":3.\r\n"
    L"Then remind me to run /hooks and trust them, because Codex skips new hooks until I do.\r\n\r\n"
    L"If you are another agent with hooks or a notify setting: run Sahran.exe --agent-start when a turn starts and --agent-done when it ends.\r\n\r\n"
    L"Leave out any event your version doesn't know. Check that the file is still valid, then show me what you changed.\r\n";
