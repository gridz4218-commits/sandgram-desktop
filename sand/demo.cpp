/*
Sandgram: example chats for pictures of the interface. By woyd (@alacud).
License: GPL-3.0-or-later with OpenSSL exception, same as Telegram Desktop.
*/
#include "ui/effects/sand_demo.h"

#include "base/call_delayed.h"
#include "base/unixtime.h"
#include "core/application.h"
#include "data/data_chat_filters.h"
#include "data/data_folder.h"
#include "data/data_peer_id.h"
#include "data/data_session.h"
#include "data/data_emoji_statuses.h"
#include "data/data_user.h"
#include "data/data_user_wallet_card.h"
#include "wallet/wallet_content.h"
#include "wallet/wallet_panel.h"
#include <QtCore/QTimer>
#include "ui/effects/sand_badges.h"
#include "data/data_user.h"
#include "history/history.h"
#include "history/history_item.h"
#include "main/main_account.h"
#include "main/main_domain.h"
#include "main/main_session.h"
#include "main/main_session_settings.h"
#include "storage/storage_facade.h"
#include "ui/effects/sand_player.h"
#include "storage/storage_shared_media.h"
#include "window/themes/window_theme.h"
#include "window/window_controller.h"
#include "window/window_session_controller.h"

#include <QtCore/QBuffer>
#include <QtGui/QImage>
#include <QtGui/QPainter>
#include <QtSvg/QSvgRenderer>

namespace Ui::Sand {
namespace {

struct Line {
	bool out = false;
	int minutes = 0;
	QString text;
	bool pinned = false;
	QString song; // File name, the first one has no cover and no duration.
	int seconds = 0;
};

struct Chat {
	uint64 id = 0;
	QString name;
	bool online = false;
	int unread = 0;
	std::vector<Line> lines;
};

[[nodiscard]] std::vector<Chat> Chats() {
	return {
		{ 1001, u"Песочница"_q, true, 0, {
			{ false, 42, u"Это песочница. Напишите что угодно — сообщение улетит песком, а я отвечу."_q, true },
			{ false, 41, u"Ещё попробуйте:\n• открыть другой чат\n• поводить мышкой по фону\n• написать длинное сообщение"_q },
			{ true, 9, u"привет"_q },
			{ false, 8, u"Ещё!"_q },
			{ true, 6, u"красиво рассыпалось"_q, true },
			{ false, 5, u"Долетело. Ни одной песчинки не потерял."_q },
			{ true, 3, u"че делаешь"_q },
			{ false, 2, u"Собираю галактику."_q, true },
			{ false, 1, u"Песок говорит «да»."_q },
		} },
		{ 1002, u"Марк"_q, false, 2, {
			{ true, 300, u"смотри какой фон"_q },
			{ false, 290, u"Откройте другой чат — фигура на фоне пересыплется"_q },
			{ false, 288, u"каждому чату своя"_q },
		} },
		{ 1003, u"Алиса"_q, true, 0, {
			{ false, 420, u"готово?"_q },
			{ true, 410, u"всё, ушёл играться"_q },
		} },
		{ 1004, u"Дана"_q, false, 0, {
			{ false, 1500, u"как тебе?"_q },
			{ true, 1490, u"сильно"_q },
			{ false, 1480, QString(), false, u"The Long Dark - Road Elegy.mp3"_q },
			{ false, 1479, QString(), false, u"Демо Sandgram - Дюны.mp3"_q, 192 },
		} },
		{ 1005, u"Тимур"_q, false, 1, {
			{ true, 4300, u"в субботу играем?"_q },
			{ false, 4290, u"да, давай в субботу"_q },
		} },
	};
}

[[nodiscard]] MTPUser User(
		uint64 id,
		const QString &name,
		bool self,
		bool online) {
	using Flag = MTPDuser::Flag;
	return MTP_user(
		MTP_flags(Flag::f_first_name
			| Flag::f_access_hash
			| Flag::f_status
			| (self ? Flag::f_self : Flag::f_contact)),
		MTP_long(id),
		MTP_long(1), // access_hash
		MTP_string(name),
		MTPstring(), // last_name
		MTPstring(), // username
		MTPstring(), // phone
		MTPUserProfilePhoto(),
		(online
			? MTP_userStatusOnline(MTP_int(base::unixtime::now() + 86400))
			: MTP_userStatusRecently(MTP_flags(0))),
		MTPint(), // bot_info_version
		MTPVector<MTPRestrictionReason>(),
		MTPstring(), // bot_inline_placeholder
		MTPstring(), // lang_code
		MTPEmojiStatus(),
		MTPVector<MTPUsername>(),
		MTPRecentStory(),
		MTPPeerColor(), // color
		MTPPeerColor(), // profile_color
		MTPint(), // bot_active_users
		MTPlong(), // bot_verification_icon
		MTPlong(), // send_paid_messages_stars
		MTPlong()); // linked_community_id
}

[[nodiscard]] MTPChat Channel(uint64 id, const QString &name) {
	using Flag = MTPDchannel::Flag;
	return MTP_channel(
		MTP_flags(Flag::f_broadcast | Flag::f_access_hash),
		MTP_long(id),
		MTP_long(1), // access_hash
		MTP_string(name),
		MTPstring(), // username
		MTP_chatPhotoEmpty(),
		MTP_int(base::unixtime::now()),
		MTPVector<MTPRestrictionReason>(),
		MTPChatAdminRights(),
		MTPChatBannedRights(),
		MTPChatBannedRights(),
		MTPint(), // participants_count
		MTPVector<MTPUsername>(),
		MTPRecentStory(),
		MTPPeerColor(), // color
		MTPPeerColor(), // profile_color
		MTPEmojiStatus(),
		MTPint(), // level
		MTPint(), // subscription_until_date
		MTPlong(), // bot_verification_icon
		MTPlong(), // send_paid_messages_stars
		MTPlong(), // linked_monoforum_id
		MTPlong(), // linked_community_id
		MTPint()); // pinned_msg_id
}

[[nodiscard]] QByteArray Cover() {
	auto image = QImage(320, 320, QImage::Format_RGB32);
	{
		auto p = QPainter(&image);
		p.setRenderHint(QPainter::Antialiasing);
		auto sky = QLinearGradient(0, 0, 0, 320);
		sky.setColorAt(0., QColor(0x2b, 0x1b, 0x5e));
		sky.setColorAt(0.5, QColor(0xc2, 0x43, 0x6f));
		sky.setColorAt(1., QColor(0xff, 0xb0, 0x67));
		p.fillRect(image.rect(), sky);
		p.setPen(Qt::NoPen);
		p.setBrush(QColor(0xff, 0xe3, 0xad));
		p.drawEllipse(QPointF(208, 188), 53, 53);
		p.setBrush(QColor(0x5a, 0x24, 0x53));
		p.drawEllipse(QPointF(70, 390), 230, 150);
		p.setBrush(QColor(0x25, 0x10, 0x2e));
		p.drawEllipse(QPointF(250, 410), 260, 140);
	}
	auto result = QByteArray();
	auto buffer = QBuffer(&result);
	image.save(&buffer, "JPG", 88);
	return result;
}

[[nodiscard]] MTPMessageMedia Song(int id, const Line &line) {
	auto thumbs = QVector<MTPPhotoSize>();
	if (line.seconds) {
		thumbs.push_back(MTP_photoCachedSize(
			MTP_string("m"),
			MTP_int(320),
			MTP_int(320),
			MTP_bytes(Cover())));
	}
	using Flag = MTPDdocument::Flag;
	return MTP_messageMediaDocument(
		MTP_flags(MTPDmessageMediaDocument::Flag::f_document),
		MTP_document(
			MTP_flags(thumbs.isEmpty() ? Flag() : Flag::f_thumbs),
			MTP_long(9000 + id),
			MTP_long(1), // access_hash
			MTP_bytes(),
			MTP_int(base::unixtime::now()),
			MTP_string("audio/mpeg"),
			MTP_long(4 * 1024 * 1024),
			MTP_vector<MTPPhotoSize>(thumbs),
			MTPVector<MTPVideoSize>(),
			MTP_int(2),
			MTP_vector<MTPDocumentAttribute>({
				MTP_documentAttributeFilename(MTP_string(line.song)),
				MTP_documentAttributeAudio(
					MTP_flags(0),
					MTP_int(line.seconds),
					MTPstring(),
					MTPstring(),
					MTPbytes()) })),
		MTPVector<MTPDocument>(), // alt_documents
		MTPPhoto(), // video_cover
		MTPint(), // video_timestamp
		MTPint()); // ttl_seconds
}

[[nodiscard]] MTPMessage Message(
		int id,
		uint64 self,
		uint64 chat,
		const Line &line) {
	using Flag = MTPDmessage::Flag;
	return MTP_message(
		MTP_flags(Flag::f_from_id
			| (line.out ? Flag::f_out : Flag())
			| (line.pinned ? Flag::f_pinned : Flag())
			| (line.song.isEmpty() ? Flag() : Flag::f_media)),
		MTP_int(id),
		MTP_peerUser(MTP_long(line.out ? self : chat)),
		MTPint(), // from_boosts_applied
		MTPstring(), // from_rank
		MTP_peerUser(MTP_long(chat)),
		MTPPeer(), // saved_peer_id
		MTPMessageFwdHeader(),
		MTPlong(), // via_bot_id
		MTPlong(), // via_business_bot_id
		MTPPeer(), // guestchat_via_from
		MTPMessageReplyHeader(),
		MTP_int(base::unixtime::now() - line.minutes * 60),
		MTP_string(line.text),
		line.song.isEmpty() ? MTPMessageMedia() : Song(id, line),
		MTPReplyMarkup(),
		MTPVector<MTPMessageEntity>(),
		MTPint(), // views
		MTPint(), // forwards
		MTPMessageReplies(),
		MTPint(), // edit_date
		MTPstring(), // post_author
		MTPlong(), // grouped_id
		MTPMessageReactions(),
		MTPVector<MTPRestrictionReason>(),
		MTPint(), // ttl_period
		MTPint(), // quick_reply_shortcut_id
		MTPlong(), // effect
		MTPFactCheck(),
		MTPint(), // report_delivery_until_date
		MTPlong(), // paid_message_stars
		MTPSuggestedPost(),
		MTPint(), // schedule_repeat_period
		MTPstring(), // summary_from_language
		MTPRichMessage());
}

[[nodiscard]] MTPDialogFilter Filter(
		int id,
		const QString &name,
		MTPDdialogFilter::Flags flags) {
	return MTP_dialogFilter(
		MTP_flags(flags),
		MTP_int(id),
		MTP_textWithEntities(
			MTP_string(name),
			MTP_vector<MTPMessageEntity>()),
		MTPstring(), // emoticon
		MTPint(), // color
		MTP_vector<MTPInputPeer>(),
		MTP_vector<MTPInputPeer>(),
		MTP_vector<MTPInputPeer>());
}

void Fill(not_null<Main::Session*> session, uint64 self) {
	auto &data = session->data();
	auto id = 1;
	auto dialogs = QVector<MTPDialog>();
	auto songs = std::vector<not_null<HistoryItem*>>();
	data.processChat(Channel(2001, u"Новости Sandgram"_q));
	for (const auto &chat : Chats()) {
		data.processUser(User(chat.id, chat.name, false, chat.online));
		auto older = QVector<MTPMessage>();
		auto pinned = std::vector<MsgId>();
		for (const auto &line : chat.lines) {
			if (line.pinned) {
				pinned.push_back(MsgId(id));
			}
			older.prepend(Message(id++, self, chat.id, line));
		}
		const auto history = data.history(peerFromUser(UserId(chat.id)));
		history->addOlderSlice(older);
		history->addNewerSlice(QVector<MTPMessage>());
		history->addOlderSlice(QVector<MTPMessage>());
		if (!pinned.empty()) {
			const auto count = int(pinned.size());
			session->storage().add(Storage::SharedMediaAddSlice(
				history->peer->id,
				MsgId(0), // topicRootId
				PeerId(0), // monoforumPeerId
				Storage::SharedMediaType::Pinned,
				std::move(pinned),
				{ 0, ServerMaxMsgId },
				count));
			history->setHasPinnedMessages(true);
		}
		for (auto i = 0; i != int(chat.lines.size()); ++i) {
			const auto item = data.message(
				history->peer,
				MsgId(id - int(chat.lines.size()) + i));
			if (item && !chat.lines[i].song.isEmpty()) {
				songs.push_back(item);
			}
		}
		const auto last = id - 1;
		dialogs.push_back(MTP_dialog(
			MTP_flags(0),
			MTP_peerUser(MTP_long(chat.id)),
			MTP_int(last),
			MTP_int(last - chat.unread),
			MTP_int(last),
			MTP_int(chat.unread),
			MTP_int(0), // unread_mentions_count
			MTP_int(0), // unread_reactions_count
			MTP_int(0), // unread_poll_votes_count
			MTP_peerNotifySettings(
				MTP_flags(0),
				MTPBool(),
				MTPBool(),
				MTPint(),
				MTPNotificationSound(),
				MTPNotificationSound(),
				MTPNotificationSound(),
				MTPBool(),
				MTPBool(),
				MTPNotificationSound(),
				MTPNotificationSound(),
				MTPNotificationSound()),
			MTPint(), // pts
			MTPDraftMessage(),
			MTPint(), // folder_id
			MTPint())); // ttl_period
	}
	SandPlayer::SetDemo(std::move(songs));
	data.applyDialogs(nullptr, QVector<MTPMessage>(), dialogs);
	using Flag = MTPDdialogFilter::Flag;
	data.chatsFilters().setPreloaded({
		MTP_dialogFilterDefault(),
		Filter(2, u"Личные"_q, Flag::f_contacts | Flag::f_non_contacts),
		Filter(3, u"Каналы"_q, Flag::f_broadcasts),
	}, false);
	data.chatsListDone(nullptr);
	data.chatsListChanged((Data::Folder*)nullptr);
}

} // namespace

void StartDemo() {
	if (qEnvironmentVariableIsEmpty("SANDGRAM_DEMO")) {
		return;
	}
	const auto account = &Core::App().domain().active();
	if (account->sessionExists()) {
		return;
	}
	constexpr auto kSelf = uint64(1000);
	account->createSession(User(kSelf, u"woyd"_q, true, true));
	const auto session = &account->session();
	Fill(session, kSelf);
	base::call_delayed(1500, session, [=] {
		const auto window = Core::App().activePrimaryWindow();
		const auto controller = window
			? window->sessionController()
			: nullptr;
		if (controller) {
			// The other themes for pictures: day-blue, night, night-green.
			const auto theme = qEnvironmentVariable("SANDGRAM_DEMO");
			if (theme.size() > 1) {
				const auto path = u":/gui/%1.tdesktop-theme"_q.arg(theme);
				Core::App().settings().setSystemDarkModeEnabled(false);
				if (theme.startsWith(u"night"_q)) {
					Window::Theme::ToggleNightMode(path);
				} else {
					Window::Theme::ApplyDefaultWithPath(path);
				}
				Window::Theme::KeepApplied();
			}
			const auto dress = [&](uint64 id, QColor center, QColor edge) {
				// The colors of real gifts, without their pictures.
				auto gift = std::make_shared<Data::EmojiStatusCollectible>();
				gift->id = id;
				gift->title = u"Example"_q;
				gift->centerColor = center;
				gift->edgeColor = edge;
				gift->patternColor = edge.darker(140);
				gift->textColor = QColor(255, 255, 255);
				controller->session().data().user(UserId(id))->setEmojiStatus(
					EmojiStatusId{ .collectible = gift });
			};
			dress(1002, QColor(0x9d, 0x70, 0xc2), QColor(0x7a, 0x4c, 0x9f));
			dress(1004, QColor(0xe0, 0x67, 0x95), QColor(0xc7, 0x45, 0x7a));
			controller->session().data().user(UserId(1004))->setWalletCard(
				Data::WalletCard{
					.address = u"UQexample0000000000000000000000000000000000000000"_q,
					.balance = int64(312'400'000'000),
				});
			controller->showPeerHistory(peerFromUser(UserId(1001)));
			if (!qEnvironmentVariableIsEmpty("SANDGRAM_WALLET")) {
				const auto weak = base::make_weak(controller);
				const auto later = [=](int seconds, Fn<void()> show) {
					QTimer::singleShot(seconds * 1000, qApp, [=] {
						if (weak.get()) {
							show();
						}
					});
				};
				later(4, [=] {
					Wallet::ShowSandExample(controller->uiShow(), false);
				});
				later(9, [=] {
					controller->hideLayer(anim::type::instant);
					Wallet::ShowSandExample(controller->uiShow(), true);
				});
				later(13, [=] {
					controller->hideLayer(anim::type::instant);
					controller->showPeerInfo(peerFromUser(UserId(1004)));
				});
				later(25, [=] {
					Wallet::ShowWallet(&controller->session());
				});
			}
			if (!qEnvironmentVariableIsEmpty("SANDGRAM_DESK")) {
				SandBadges::ShowPanel(controller);
			}
		}
	});
}

// Drawn for Sandgram, these are not the gifts of Telegram.
QImage DemoGift(int index, int side) {
	static constexpr const char *kPictures[] = {
		R"svg(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 100 100"><defs><linearGradient id="ga1" x1="0" y1="0" x2="0.35" y2="1"><stop stop-color="#ffe2a8"/><stop offset=".5" stop-color="#f0a04a"/><stop offset="1" stop-color="#b2572a"/></linearGradient><linearGradient id="ga2" x1="0" y1="0" x2="0.35" y2="1"><stop stop-color="#c98a55"/><stop offset=".5" stop-color="#8c5429"/><stop offset="1" stop-color="#5d3216"/></linearGradient></defs><path d="M37 10h26v13H37z" fill="url(#ga2)"/><path d="M39 21h22v9c13 5 21 16 21 31 0 20-14 33-32 33S18 81 18 61c0-15 8-26 21-31z" fill="#cfe9ff" fill-opacity=".34"/><path d="M21 62c10-8 18 3 29-3s18-5 29-1c1 20-11 33-29 33S21 80 21 62z" fill="url(#ga1)"/><path d="M23 74c9-6 17 2 27-2s18-3 26 0c-4 11-14 19-26 19S27 85 23 74z" fill="#a1492c"/><circle cx="60" cy="47" r="5" fill="#fff3cf"/><path d="M39 21h22v9c13 5 21 16 21 31 0 20-14 33-32 33S18 81 18 61c0-15 8-26 21-31z" fill="none" stroke="#fff" stroke-opacity=".75" stroke-width="2.4"/><path d="M27 50c2-7 6-11 11-14" fill="none" stroke="#fff" stroke-width="4.5" stroke-linecap="round"/></svg>)svg",
		R"svg(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 100 100"><defs><linearGradient id="gb1" x1="0" y1="0" x2="0.35" y2="1"><stop stop-color="#fff0a6"/><stop offset=".5" stop-color="#f5bd2e"/><stop offset="1" stop-color="#b06f0c"/></linearGradient><linearGradient id="gb2" x1="0" y1="0" x2="0.35" y2="1"><stop stop-color="#ffd95e"/><stop offset=".5" stop-color="#d28d12"/><stop offset="1" stop-color="#8a5206"/></linearGradient></defs><path d="M12 30l19 17L50 14l19 33 19-17-8 47H20z" fill="url(#gb1)" stroke="#8f5a0a" stroke-width="1.5" stroke-linejoin="round"/><path d="M50 14l19 33 19-17-8 47H50z" fill="#a8650a" fill-opacity=".28"/><rect x="18" y="75" width="64" height="13" rx="6" fill="url(#gb2)"/><circle cx="12" cy="28" r="6" fill="#ffe071"/><circle cx="50" cy="12" r="7" fill="#ffe887"/><circle cx="88" cy="28" r="6" fill="#ffd34f"/><path d="M50 50l9 10-9 11-9-11z" fill="#e8385a"/><path d="M50 50l9 10H41z" fill="#ff8a9f"/><circle cx="31" cy="65" r="4.5" fill="#46b4f2"/><circle cx="69" cy="65" r="4.5" fill="#46b4f2"/><path d="M22 41l5 30" stroke="#fff" stroke-opacity=".7" stroke-width="3" stroke-linecap="round"/></svg>)svg",
		R"svg(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 100 100"><defs><linearGradient id="gc1" x1="0" y1="0" x2="0.35" y2="1"><stop stop-color="#e8fbff"/><stop offset=".5" stop-color="#7cd0fa"/><stop offset="1" stop-color="#2f86dc"/></linearGradient></defs><path d="M27 20h46l20 24-43 46L7 44z" fill="url(#gc1)"/><path d="M27 20l7 24H7z" fill="#bdeaff"/><path d="M73 20l-7 24h27z" fill="#5fb7f0"/><path d="M27 20h46L66 44H34z" fill="#e6f8ff"/><path d="M34 44h32L50 90z" fill="#8fd8fc"/><path d="M7 44h27l16 46z" fill="#5db9f3"/><path d="M93 44H66L50 90z" fill="#2c7fd2"/><path d="M27 20h46l20 24-43 46L7 44z" fill="none" stroke="#fff" stroke-opacity=".65" stroke-width="1.8" stroke-linejoin="round"/><path d="M41 27h14" stroke="#fff" stroke-width="4" stroke-linecap="round"/><path d="M84 8l2.5 6.500L93 17l-6.5 2.500L84 26l-2.5-6.500L75 17l6.5-2.500z" fill="#fff"/></svg>)svg",
		R"svg(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 100 100"><defs><linearGradient id="gd1" x1="0" y1="0" x2="1" y2="1"><stop stop-color="#fff"/><stop offset=".5" stop-color="#e9ecf3"/><stop offset="1" stop-color="#a9b0c2"/></linearGradient><linearGradient id="gd2" x1="0" y1="0" x2="0.35" y2="1"><stop stop-color="#ff8d7a"/><stop offset=".5" stop-color="#ea4b45"/><stop offset="1" stop-color="#9e2534"/></linearGradient></defs><g transform="rotate(38 50 50)"><path d="M41 80c1 10 4 14 9 19 5-5 8-9 9-19z" fill="#ffb52e"/><path d="M45 80c1 6 2 8 5 12 3-4 4-6 5-12z" fill="#fff2b8"/><path d="M34 55c-12 6-15 16-14 28l16-8zM66 55c12 6 15 16 14 28l-16-8z" fill="url(#gd2)"/><path d="M50 3c14 11 19 27 19 43 0 14-3 25-7 34H38c-4-9-7-20-7-34C31 30 36 14 50 3z" fill="url(#gd1)"/><path d="M50 3c8 6 13 14 16 23H34C37 17 42 9 50 3z" fill="url(#gd2)"/><circle cx="50" cy="43" r="10" fill="#39425c"/><circle cx="50" cy="43" r="7" fill="#6fc3f6"/><path d="M46 41c1-2 2-3 4-3" stroke="#fff" stroke-width="2.2" stroke-linecap="round" fill="none"/><path d="M50 60v18" stroke="#c33a3d" stroke-width="5" stroke-linecap="round"/></g></svg>)svg",
		R"svg(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 100 100"><defs><linearGradient id="ge1" x1="0" y1="0" x2="0.35" y2="1"><stop stop-color="#8af0b3"/><stop offset=".5" stop-color="#22a566"/><stop offset="1" stop-color="#0a5134"/></linearGradient><linearGradient id="ge2" x1="0" y1="0" x2="0.35" y2="1"><stop stop-color="#fff0a6"/><stop offset=".5" stop-color="#f0b62d"/><stop offset="1" stop-color="#a56c0c"/></linearGradient></defs><path d="M50 4a7 7 0 0 1 0 14" fill="none" stroke="#e9b63a" stroke-width="3.4"/><rect x="40" y="15" width="20" height="13" rx="4" fill="url(#ge2)"/><circle cx="50" cy="60" r="34" fill="url(#ge1)"/><path d="M17 52c20 9 46 9 66 0 1 5 1 9 .4 14-20 9-46 9-66.8 0-.6-5-.6-9 .4-14z" fill="url(#ge2)"/><path d="M50 57l2.6 5.2 5.8.8-4.2 4 1 5.700L50 70l-5.2 2.7 1-5.7-4.2-4 5.8-.8z" fill="#fff"/><path d="M29 43c3-6 7-9 13-11" stroke="#fff" stroke-opacity=".85" stroke-width="5" stroke-linecap="round" fill="none"/></svg>)svg",
		R"svg(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 100 100"><defs><linearGradient id="gf1" x1="0" y1="0" x2="1" y2="1"><stop stop-color="#f3edff"/><stop offset=".5" stop-color="#a994f5"/><stop offset="1" stop-color="#5a43b8"/></linearGradient><linearGradient id="gf2" x1="0" y1="0" x2="0.35" y2="1"><stop stop-color="#6b6488"/><stop offset=".5" stop-color="#3d3856"/><stop offset="1" stop-color="#221e36"/></linearGradient></defs><path d="M27 22H11c0 20 7 30 21 32M73 22h16c0 20-7 30-21 32" fill="none" stroke="#8a74e0" stroke-width="6.5" stroke-linecap="round"/><path d="M24 12h52c1 30-7 50-26 52C31 62 23 42 24 12z" fill="url(#gf1)"/><path d="M50 12h26c1 30-7 50-26 52z" fill="#3f2c98" fill-opacity=".25"/><path d="M45 62h10l3 14H42z" fill="#7a63d6"/><rect x="28" y="75" width="44" height="15" rx="5" fill="url(#gf2)"/><path d="M50 24l3.6 7.3 8 1.1-5.8 5.6 1.4 8L50 42.2 42.8 46l1.4-8-5.8-5.6 8-1.100z" fill="#fff"/><path d="M31 19c0 11 1 18 4 25" stroke="#fff" stroke-opacity=".8" stroke-width="4" stroke-linecap="round" fill="none"/></svg>)svg",
	};
	auto result = QImage(side, side, QImage::Format_ARGB32_Premultiplied);
	result.fill(Qt::transparent);
	auto p = QPainter(&result);
	p.setRenderHint(QPainter::Antialiasing);
	auto svg = QSvgRenderer(QByteArray(kPictures[index % 6]));
	svg.render(&p, QRectF(0, 0, side, side));
	return result;
}

} // namespace Ui::Sand
