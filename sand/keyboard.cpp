/*
Sandgram: Russian words typed with the English keyboard.
By woyd (@alacud).
License: GPL-3.0-or-later with OpenSSL exception, same as Telegram Desktop.
*/
#include "ui/effects/sand_keyboard.h"

#include <QtCore/QSet>
#include <QtCore/QStringList>

#ifdef Q_OS_WIN
#include <windows.h>
#endif // Q_OS_WIN

namespace SandKeyboard {
namespace {

constexpr auto kLatin = "qwertyuiop[]asdfghjkl;'zxcvbnm,.`"
	"QWERTYUIOP{}ASDFGHJKL:\"ZXCVBNM<>~";
constexpr auto kRussian = "йцукенгшщзхъфывапролджэячсмитьбюё"
	"ЙЦУКЕНГШЩЗХЪФЫВАПРОЛДЖЭЯЧСМИТЬБЮЁ";

// English words, names and usual short forms start with these letters.
// Such a word is left alone, whatever it could be in Russian.
constexpr auto kStarts =
	"ab ac ad ae af ag ah ai ak al am an ap ar as at au av aw ax ay az "
	"ba be bi bl bo br bu by ca ce ch ci cl co cr cu cy da de di do dr "
	"du dw dy ea ec ed ef eg ei ej el em en ep eq er es et eu ev ex ey "
	"fa fe fi fl fo fr fu ga ge gi gl gn go gr gu gy ha he hi ho ht hu "
	"hy ic id ie if ig il im in io ir is it iv ja je ji jo js ju ka ke "
	"kh ki kn ko kr ku la le li lo lu ly ma me mi mo mu my na ne ni no "
	"nu ny oa ob oc od of oh oi ok ol om on oo op or os ot ou ov ow ox "
	"oy pa pc pe ph pi pl po pr ps pu qu ra re rh ri ro ru sa sc se sh "
	"si sk sl sm sn so sp sq st su sw sy ta te tg th ti to tr ts tu tv "
	"tw ty ub ug uh uk ul um un up ur us ut va ve vi vk vo vs wa we wh "
	"wi wo wr ww xb xe ya ye yo yu za ze zi zo";

// These are only in short forms: ltd, gpu, dns. Two letters say nothing, but
// three of them without a vowel are Russian, if it is not a known form.
constexpr auto kForms =
	"aa aj ao aq bb bc bd bf bg bm bs bt bw cb cc cd cm cp cs ct cv cz "
	"db dc dd dh dj dl dm dn dp dv eb ee eh ek eo ew ez fb ff fm fp ft "
	"fx fy gb gg gh gm gp gt hd hm hp hq hr hw hz ia ib ii ik ip iq ix "
	"jp kb kg kk kl km kt kw ky lb lc lg ll lm lp lt lv mb mc md mg mk "
	"ml mm mn mp mr ms mt mv nb nc nf ng nl np nt nv oe og oz pd pf pg "
	"pm pn pt pv px py qa qi qr rb rc rd rf rg rn rp rs rt rx ry sb sd "
	"sr ss sv tb tc td tf tk tl tm tt tx uo uv ux uz vc vl vm vp vr vt "
	"vu wb wc wp wt xa xd xi xl xm xo xp xs xx yi yt zh zu zz";
constexpr auto kKnown =
	"ltd lte lts dcs dbs dlc dll dns dps dpi drm dvd dvr gpt gps gpu gta gtx "
	"gdp hdr hdd hdmi hltv hbd hmm hmmm fps fpv ftp fbi pdf pdfs pls plz png "
	"psd ptr ptsd pvp pve npm ngl nvm nft nfts nbd nsfw npc npcs mp3 mp4 mpg "
	"mvp mmr mmo mdr mbps mhz msg msgs msi btw bts bmw btc bff brb brr bbc bg3 "
	"bsd cmd cmm cdn cpl cpm cps cpu csgo css csv ctr ctrl cvv cv2 cfg cnn cbd "
	"rtx rpg rtsp rgb rn rly rdp rdr rnd rnb rfc rss rng rpc sdk sql ssd ssh "
	"ssl svg src srv srs sms smth sftp sdxl tcp ttl ttv tts tbh tby tkt tmr "
	"tmrw tldr thx tnt tpm vpn vps vpc vcs vhs vfx vbs vr vrc wtf wtv wdym wp "
	"wsl wsp xbox xps xlsx xml xmpp xss xdd xddd xmr zsh kfc kpd kpi kgb kms "
	"kvm kbps ddos ddr ddl dm dms dmg dj djs lcd lmk lmfao lfg llm llms llc "
	"lgbt lvl lgtm lpg lps fwd fml fmt ffs ffmpeg fc fcs fdm mcdonalds mc mcs "
	"mlb mls mlm mms mtv nba nbc ncs nda ndk nfc nfl nfs nhl ntfs nvidia nvme "
	"pcb pcm pcs pct pgp php pkg pm pmed ppp pps ppt pptx pwd pwn pwned xp xd "
	"ngrok nginx nmap jdk jvm jwt jpg jpeg jpn jsx json jquery kde ksm qwe qr";

// The same is wrong for these, they are very usual in Russian: как, привет.
constexpr auto kRussianWords =
	"ghb rfr yfl yt; tckb nfr nfv nen ult vyt vjq vjt nsc ljv dfc dct dcz "
	"dct; ,ele cgfcb kflyj yjhv pltcm nt,t vtyz ctqxfc yt yt; tot";

[[nodiscard]] QString Mapped(
		const QString &text,
		const char *from,
		const char *to) {
	const auto source = QString::fromUtf8(from);
	const auto target = QString::fromUtf8(to);
	auto result = text;
	for (auto &ch : result) {
		if (const auto i = source.indexOf(ch); i >= 0) {
			ch = target[i];
		}
	}
	return result;
}

[[nodiscard]] QSet<QString> Split(const char *list) {
	auto result = QSet<QString>();
	for (const auto &part : QString::fromUtf8(list).split(
			' ',
			Qt::SkipEmptyParts)) {
		result.insert(part);
	}
	return result;
}

// Two letters that can not stand at the start of a Russian word.
[[nodiscard]] bool RussianStart(QChar first, QChar second) {
	const auto vowels = QString::fromUtf8("аеёиоуыэюя");
	const auto no = QString::fromUtf8("ъьы");
	if (no.contains(first) || QString::fromUtf8("ъь").contains(second)) {
		return false;
	} else if (vowels.contains(first)) {
		return second != QString::fromUtf8("ы")[0];
	} else if (vowels.contains(second)) {
		return !(QString::fromUtf8("йщ").contains(first)
			&& QString::fromUtf8("ыэюя").contains(second));
	}
	static const auto Pairs = Split("бл бр вб вв вг вд вж вз вк вл вм вн вп вр "
		"вс вт вх вч вш вы гд гл гн гр дв дл дн др жд жм зв зд зл зм зн зр кв "
		"кл кн кр кс кт мн мр мс нр пл пн пр пс пт пч рж рт ск сл см сн сп ср "
		"ст сх сч сш тв тк тл тр тщ фл фр хв хл хм хн хр цв чв чл чт чь шв шк "
		"шл шм шн шп шт св сб сг сд сж сз сц сф");
	return Pairs.contains(QString(first) + second);
}

[[nodiscard]] bool Letter(QChar ch) {
	const auto code = ch.unicode();
	return (code >= 'a' && code <= 'z') || (code >= 'A' && code <= 'Z');
}

} // namespace

QString ToRussian(const QString &text) {
	return Mapped(text, kLatin, kRussian);
}

QString ToLatin(const QString &text) {
	return Mapped(text, kRussian, kLatin);
}

int WrongWord(const QString &text) {
	static const auto Starts = Split(kStarts);
	static const auto Words = Split(kRussianWords);
	auto start = int(text.size());
	while (start > 0 && !text[start - 1].isSpace()) {
		--start;
	}
	const auto word = text.mid(start);
	if (word.size() < 2 || word.size() > 24 || !Letter(word[1])) {
		return -1;
	} else if (!Letter(word[0])
		&& !QString::fromLatin1(",;[").contains(word[0])
		&& !(word[0] == '\'' && word[1].toLower() == 'n')) {
		return -1; // Only the Russian letters that are on these keys.
	}
	for (const auto ch : word) {
		if (!Letter(ch) && !QString::fromLatin1("[];',.`").contains(ch)) {
			return -1;
		}
	}
	const auto lower = word.toLower();
	if (word == word.toUpper()) {
		return -1; // USB, GPU and others.
	} else if (Words.contains(lower)) {
		return start;
	}
	static const auto Forms = Split(kForms);
	static const auto Known = Split(kKnown);
	const auto pair = lower.left(2);
	const auto russian = ToRussian(pair);
	if (Starts.contains(pair) || !RussianStart(russian[0], russian[1])) {
		return -1;
	} else if (!Forms.contains(pair)) {
		return start;
	}
	const auto first = lower.left(3);
	for (const auto ch : first) {
		if (QString::fromLatin1("aeiouy").contains(ch)) {
			return -1;
		}
	}
	if (word.size() < 3) {
		return -1;
	}
	for (const auto &form : Known) {
		if (form.startsWith(lower) || lower.startsWith(form)) {
			return -1;
		}
	}
	return start;
}

bool Switch(bool russian) {
#ifdef Q_OS_WIN
	HKL list[32] = { nullptr };
	const auto count = GetKeyboardLayoutList(32, list);
	const auto wanted = WORD(russian ? LANG_RUSSIAN : LANG_ENGLISH);
	for (auto i = 0; i < count; ++i) {
		const auto language = LOWORD(reinterpret_cast<ULONG_PTR>(list[i]));
		if (PRIMARYLANGID(language) == wanted) {
			return ActivateKeyboardLayout(list[i], KLF_SETFORPROCESS)
				!= nullptr;
		}
	}
#endif // Q_OS_WIN
	return false;
}

} // namespace SandKeyboard
