// Sandgram local copies. GPL-3.0-or-later with OpenSSL exception.
#include "ui/effects/sand_archive.h"

#include "data/data_document.h"
#include "data/data_document_media.h"
#include "data/data_session.h"
#include "data/data_file_origin.h"
#include "data/data_media_types.h"
#include "data/data_peer.h"
#include "data/data_photo_media.h"
#include "history/history.h"
#include "history/history_item.h"
#include "lang/lang_keys.h"
#include "main/main_session.h"
#include "mainwidget.h"
#include "storage/file_download.h"
#include "ui/effects/sand.h"
#include "ui/layers/generic_box.h"
#include "ui/painter.h"
#include "ui/widgets/buttons.h"
#include "ui/widgets/checkbox.h"
#include "ui/widgets/labels.h"
#include "ui/wrap/vertical_layout.h"
#include "window/window_peer_menu.h"
#include "window/window_session_controller.h"
#include "styles/style_boxes.h"
#include "styles/style_layers.h"
#include "styles/style_widgets.h"

#include <QtCore/QDateTime>
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QUrl>
#include <QtCore/QSaveFile>
#include <QtCore/QSettings>
#include <QtCore/QStandardPaths>
#include <QtCore/QTemporaryDir>
#include <QtCore/QTimer>
#include <QtGui/QDesktopServices>
#include <QtGui/QPainterPath>
#include <QtWidgets/QApplication>
#include <map>

namespace SandArchive {
namespace {

using Ui::Sand::Word;

QSettings Settings() {
	return QSettings(u"woyd"_q, u"Sandgram"_q);
}

int &Style() {
	static auto value = std::clamp(Settings().value(
		u"deliveryStyle"_q, 0).toInt(), 0, 3);
	return value;
}

QString Key(Main::Session *session) {
	return u"deleted/"_q + QString::number(session->uniqueId());
}

QString Folder(Main::Session *session) {
	const auto root = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
	return root.isEmpty() ? QString() : root + '/' + Key(session);
}

bool Write(const QString &path, const QByteArray &bytes) {
	auto file = QSaveFile(path);
	return file.open(QIODevice::WriteOnly)
		&& file.write(bytes) == bytes.size()
		&& file.commit();
}

// Keep media views alive independently of the message, never the HistoryItem.
struct Transfer {
	PhotoData *photo = nullptr;
	DocumentData *doc = nullptr;
	std::shared_ptr<Data::PhotoMedia> image;
	std::shared_ptr<Data::DocumentMedia> file;
	std::unique_ptr<QTemporaryDir> temp;
	QString destination;
	crl::time until = 0;
};

struct State {
	bool enabled = false;
	std::map<FullMsgId, Transfer> pending;
	QTimer timer;
};

bool Flush(const Transfer &job) {
	if (job.destination.isEmpty()) {
		return false;
	}
	if (job.image) {
		if (!job.image->loaded()) {
			return false;
		}
		const auto part = job.destination + u".part"_q;
		if (job.image->saveToFile(part)) {
			QFile::rename(part, job.destination);
		}
		QFile::remove(part);
		return true;
	}
	if (!job.file->loaded(true)) {
		return false;
	}
	const auto bytes = job.file->bytes();
	if (bytes.isEmpty()) {
		QFile::copy(job.doc->filepath(true), job.destination);
	} else {
		Write(job.destination, bytes);
	}
	return true;
}

State &Get(Main::Session *session) {
	static std::map<Main::Session*, State> states;
	const auto [i, added] = states.try_emplace(session);
	auto &state = i->second;
	if (added) {
		state.enabled = Settings().value(Key(session), false).toBool();
		session->lifetime().add([=] { states.erase(session); });
		QObject::connect(&state.timer, &QTimer::timeout, [&state] {
			const auto now = crl::now();
			std::erase_if(state.pending, [=](auto &entry) {
				return Flush(entry.second) || entry.second.until < now;
			});
			if (state.pending.empty()) {
				state.timer.stop();
			}
		});
	}
	return state;
}

void Capture(not_null<HistoryItem*> item, bool deleted) {
	const auto session = &item->history()->session();
	auto &state = Get(session);
	if (!state.enabled || item->out() || !item->isRegular()
		|| item->isService() || item->ttlDestroyAt() || item->forbidsSaving()
		|| !item->allowsForward()) {
		return;
	}
	const auto media = item->media();
	const auto doc = media ? media->document() : nullptr;
	const auto photo = media ? media->photo() : nullptr;
	const auto voice = doc && doc->isVoiceMessage();
	const auto video = doc && (doc->isVideoMessage() || doc->isVideoFile());
	const auto supported = (photo && !photo->hasVideo())
		|| ((voice || video) && !doc->forbidsFileSave());
	const auto id = item->fullId();
	auto path = QString();
	if (deleted) {
		const auto dir = Folder(session);
		if (dir.isEmpty() || !QDir().mkpath(dir)) {
			return;
		}
		path = dir + '/' + QString::number(item->history()->peer->id.value)
			+ '_' + QString::number(item->id.bare);
		const auto text = item->originalText().text;
		if (!text.isEmpty()) {
			Write(path + u".txt"_q, text.toUtf8());
		}
	}
	if (!supported || (!deleted && doc && doc->size > 64 * 1024 * 1024)) {
		return;
	}
	// Bound speculative downloads. Deleted items get priority.
	auto &jobs = state.pending;
	if (!jobs.contains(id) && jobs.size() >= 8) {
		const auto old = std::find_if(jobs.begin(), jobs.end(), [](const auto &pair) {
			const auto &entry = pair.second;
			return entry.destination.isEmpty()
				&& (!entry.doc || !entry.doc->loading())
				&& (!entry.photo || !entry.photo->loading(Data::PhotoSize::Large));
		});
		if (old == jobs.end()) {
			return;
		}
		jobs.erase(old);
	}
	auto &job = jobs[id];
	if (job.doc != doc || job.photo != photo) {
		job = Transfer();
		job.doc = doc;
		job.photo = photo;
	}
	job.until = crl::now() + 300000;
	if (deleted) {
		job.destination = path + (photo ? u".jpg"_q : voice ? u".ogg"_q : u".mp4"_q);
	}
	if (photo) {
		job.image = photo->createMediaView();
		if (!job.image->loaded() && !photo->loading(Data::PhotoSize::Large)) {
			photo->load(id);
		}
	} else {
		job.file = doc->createMediaView();
		if (!job.file->loaded(true) && !doc->loading()) {
			if (doc->size <= Storage::kMaxFileInMemory) {
				doc->save(id, QString());
			} else if (doc->size <= 64 * 1024 * 1024) {
				job.temp = std::make_unique<QTemporaryDir>();
				if (job.temp->isValid()) {
					doc->save(id, job.temp->filePath(u"video.mp4"_q));
				}
			}
		}
	}
	if (deleted && Flush(job)) {
		jobs.erase(id);
	} else if (!state.timer.isActive()) {
		state.timer.start(1000);
	}
}

void ArchiveBox(
		not_null<Ui::GenericBox*> box,
		not_null<Window::SessionController*> controller) {
	const auto session = &controller->session();
	const auto folder = Folder(session);
	box->setTitle(rpl::single(Word("Deleted messages", "Удалённые сообщения")));
	const auto label = [=](const QString &text) {
		const auto row = box->addRow(object_ptr<Ui::FlatLabel>(box, text, st::boxLabel));
		row->setSelectable(true);
	};
	label(Word("Incoming messages only. Media up to 64 MB downloads automatically. Copies remain unencrypted on this PC until you remove them.",
		"Только входящие. Медиа до 64 МБ загружаются автоматически. Копии хранятся на ПК без шифрования, пока вы их не удалите."));
	const auto toggle = box->addRow(object_ptr<Ui::Checkbox>(
		box, Word("Save deleted messages", "Сохранять удалённые сообщения"),
		Get(session).enabled, st::defaultBoxCheckbox));
	toggle->checkedChanges() | rpl::on_next([=](bool on) {
		auto &state = Get(session);
		state.enabled = on;
		Settings().setValue(Key(session), on);
		if (!on) {
			state.timer.stop();
			state.pending.clear();
		}
	}, toggle->lifetime());
	const auto link = [=](const QString &title, Fn<void()> action) {
		const auto button = box->addRow(object_ptr<Ui::LinkButton>(box, title));
		button->setClickedCallback(std::move(action));
	};
	if (!folder.isEmpty()) {
		link(Word("Open archive folder", "Открыть папку архива"), [=] {
			if (QDir().mkpath(folder)) {
				QDesktopServices::openUrl(QUrl::fromLocalFile(folder));
			}
		});
		const auto files = QDir(folder).entryInfoList(
			{ u"*.txt"_q, u"*.jpg"_q, u"*.ogg"_q, u"*.mp4"_q },
			QDir::Files | QDir::NoSymLinks, QDir::Time);
		for (const auto &info : files.mid(0, 30)) {
			const auto path = info.absoluteFilePath();
			const auto stamp = info.lastModified().toString(u"dd.MM HH:mm"_q)
				+ u" · "_q + info.suffix().toUpper();
			const auto plain = info.suffix() == u"txt"_q;
			auto text = QString();
			if (plain) {
				auto file = QFile(path);
				if (!file.open(QIODevice::ReadOnly)) {
					continue;
				}
				text = QString::fromUtf8(file.read(65536));
				label(text.left(250));
			} else {
				const auto name = info.completeBaseName();
				link(name + u" · "_q + QString::number(info.size() / 1024) + u" KB"_q, [=] {
					QDesktopServices::openUrl(QUrl::fromLocalFile(path));
				});
			}
			link(stamp + u" · "_q + Word("Send a copy", "Отправить копию"), [=] {
				if (plain) {
					Window::ShowChooseRecipientBox(controller, [=](not_null<Data::Thread*> thread) {
						return controller->content()->shareUrl(thread, QString(), text);
					});
				} else {
					controller->content()->handleStartFiles({ path });
				}
			});
		}
	}
	box->addButton(tr::lng_close(), [=] { box->closeBox(); });
}

} // namespace

void Received(not_null<HistoryItem*> item) {
	Capture(item, false);
}

void Deleted(not_null<HistoryItem*> item) {
	Capture(item, true);
}

bool Finishing(not_null<DocumentData*> document) {
	for (const auto &[id, job] : Get(&document->session()).pending) {
		if (job.doc == document.get() && !job.destination.isEmpty()) {
			return true;
		}
	}
	return false;
}

void Show(not_null<Window::SessionController*> controller) {
	controller->show(Box(ArchiveBox, controller));
}

QString Marks() {
	switch (Style()) {
	case 1: return u"♥  ♥♥"_q;
	case 2: return u"★  ★★"_q;
	case 3: return u"●  ●●"_q;
	default: return u"✓  ✓✓"_q;
	}
}

void Cycle() {
	Style() = (Style() + 1) % 4;
	Settings().setValue(u"deliveryStyle"_q, Style());
	for (const auto window : QApplication::topLevelWidgets()) {
		window->update();
	}
}

bool Paint(QPainter &p, QPoint point, int outer, bool unread, QColor color) {
	const auto mode = Style();
	if (!mode) {
		return false;
	}
	auto path = QPainterPath();
	if (mode == 1) {
		path.moveTo(4., 7.6);
		path.cubicTo(-4., 2., 2., -2., 4., 1.8);
		path.cubicTo(6., -2., 12., 2., 4., 7.6);
	} else if (mode == 2) {
		path.moveTo(4., 0.);
		path.lineTo(5.2, 2.7);
		path.lineTo(8., 3.);
		path.lineTo(6., 5.);
		path.lineTo(6.5, 8.);
		path.lineTo(4., 6.5);
		path.lineTo(1.5, 8.);
		path.lineTo(2., 5.);
		path.lineTo(0., 3.);
		path.lineTo(2.8, 2.7);
		path.closeSubpath();
	} else {
		path.addEllipse(QRectF(1., 1., 6., 6.));
	}
	p.save();
	p.setRenderHint(QPainter::Antialiasing);
	const auto unit = style::ConvertScale(16) / 16.;
	const auto center = style::rtlpoint(point + QPoint(style::ConvertScale(9),
		style::ConvertScale(10)), outer);
	p.translate(center);
	p.scale(unit, unit);
	p.fillPath(path.translated(unread ? -4. : -8., -4.), color);
	if (!unread) {
		p.fillPath(path.translated(0., -4.), color);
	}
	p.restore();
	return true;
}

} // namespace SandArchive
