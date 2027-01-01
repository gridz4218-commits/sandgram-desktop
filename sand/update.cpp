/*
Sandgram: updates from GitHub and one folder for the data. By woyd (@alacud).
License: GPL-3.0-or-later with OpenSSL exception, same as Telegram Desktop.
*/
#include "ui/effects/sand_update.h"

#include "base/openssl_help.h"
#include "base/zlib_help.h"
#include "core/application.h"
#include "settings.h"
#include "ui/effects/sand.h"

#include <QtCore/QDateTime>
#include <QtCore/QCryptographicHash>
#include <QtCore/QDir>
#include <QtCore/QDirIterator>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QTimer>
#include <QtCore/QVersionNumber>
#include <QtGui/QDesktopServices>
#include <QtNetwork/QNetworkAccessManager>
#include <QtNetwork/QNetworkReply>
#include <QtNetwork/QNetworkRequest>

namespace SandUpdate {
namespace {

using Ui::Sand::Word;

// The number of the project stays the same when the account is renamed.
constexpr auto kLatest = "https://api.github.com/repositories/"
	"1510562973/releases/latest";
constexpr auto kReleases = "https://api.github.com/repositories/"
	"1510562973/releases?per_page=50";
constexpr auto kFirstCheck = 20 * 1000;
constexpr auto kRetry = 5 * 60 * 1000;
constexpr auto kNextCheck = 6 * 60 * 60 * 1000;
constexpr auto kMaxArchive = 400 * 1024 * 1024;
constexpr auto kMaxProgram = 900 * 1024 * 1024;

// The public halves of the keys that sign the releases, 32 bytes in base64.
// The private ones are never on GitHub, so a stolen account or a token is
// not enough to replace the program. Without a key nothing is installed by
// itself: a person presses the button, as on the page, and the file has to
// be the one that GitHub describes.
constexpr auto kKeys = std::array<const char*, 2>{
	"", // The main one.
	"", // The spare one.
};
constexpr auto kSignature = 64;

struct Found {
	QString link;
	QString signature; // The link to it.
	QString version;
	QString page;
	QByteArray hash;
};

[[nodiscard]] rpl::variable<Status> &Variable() {
	static auto Result = rpl::variable<Status>();
	return Result;
}

[[nodiscard]] Found &Archive() {
	static auto Result = Found();
	return Result;
}

bool &TesterState() {
	static auto Result = false;
	return Result;
}

[[nodiscard]] QNetworkAccessManager *Network() {
	static const auto Result = new QNetworkAccessManager(
		QCoreApplication::instance());
	return Result;
}

[[nodiscard]] QNetworkRequest Request(const QString &link) {
	auto result = QNetworkRequest(QUrl(link));
	result.setRawHeader("User-Agent", "Sandgram");
	result.setAttribute(
		QNetworkRequest::RedirectPolicyAttribute,
		QNetworkRequest::NoLessSafeRedirectPolicy);
	return result;
}

void Set(State state, int percent = 0) {
	auto now = Variable().current();
	now.state = state;
	now.percent = percent;
	Variable() = now;
}

[[nodiscard]] bool HasKeys() {
	return ranges::any_of(kKeys, [](const char *key) { return *key; });
}

[[nodiscard]] QStringList GitHubParts(const QString &link) {
	const auto url = QUrl(link);
	return (url.scheme() == u"https"_q
		&& url.host() == u"github.com"_q
		&& url.port() < 0
		&& url.userInfo().isEmpty())
		? url.path().split('/', Qt::SkipEmptyParts)
		: QStringList();
}

// The page of the release is asked by the number of the project, so its name
// may change, but the file must be from the same project and release.
[[nodiscard]] bool GoodLink(
		const QString &link,
		const QString &page,
		const QString &tag,
		const QString &name) {
	const auto parts = GitHubParts(link);
	const auto mine = GitHubParts(page);
	return (parts.size() == 6)
		&& (mine.size() >= 3)
		&& !parts[0].compare(mine[0], Qt::CaseInsensitive)
		&& !parts[1].compare(mine[1], Qt::CaseInsensitive)
		&& (mine[2] == u"releases"_q)
		&& (parts[2] == u"releases"_q)
		&& (parts[3] == u"download"_q)
		&& (parts[4] == tag)
		&& (parts[5] == name);
}

// The version is signed too, an old file can not be shown as a new one.
[[nodiscard]] bool GoodSignature(
		const QByteArray &signature,
		const QString &version,
		const QByteArray &hash) {
	if (signature.size() != kSignature || hash.size() != 32) {
		return false;
	}
	const auto text = "Sandgram release\n"
		+ version.toUtf8()
		+ '\n'
		+ hash.toHex()
		+ '\n';
	const auto bytes = [](const QByteArray &data) {
		return reinterpret_cast<const unsigned char*>(data.constData());
	};
	for (const auto encoded : kKeys) {
		const auto raw = QByteArray::fromBase64(encoded);
		if (raw.size() != 32) {
			continue;
		}
		const auto key = EVP_PKEY_new_raw_public_key(
			EVP_PKEY_ED25519,
			nullptr,
			bytes(raw),
			raw.size());
		const auto context = EVP_MD_CTX_new();
		const auto good = key
			&& context
			&& (EVP_DigestVerifyInit(
				context,
				nullptr,
				nullptr,
				nullptr,
				key) == 1)
			&& (EVP_DigestVerify(
				context,
				bytes(signature),
				signature.size(),
				bytes(text),
				text.size()) == 1);
		EVP_MD_CTX_free(context);
		EVP_PKEY_free(key);
		if (good) {
			return true;
		}
	}
	return false;
}

[[nodiscard]] QString OldProgram() {
	return cExeDir() + u"Sandgram.old.exe"_q;
}

[[nodiscard]] QString NewProgram() {
	return cExeDir() + u"Sandgram.new.exe"_q;
}

void Load();

void Check(bool quiet) {
	if (!quiet) {
		Set(State::Checking);
	}
	const auto tester = TesterState();
	auto request = Request(QString::fromLatin1(
		tester ? kReleases : kLatest));
	request.setTransferTimeout(20000);
	const auto reply = Network()->get(request);
	QObject::connect(reply, &QNetworkReply::finished, reply, [=] {
		reply->deleteLater();
		const auto state = Variable().current().state;
		if (quiet && (state == State::Loading || state == State::Ready)) {
			// It was asked before the press, now it would only be in the way.
			return;
		}
		const auto fail = [&] {
			if (!quiet) {
				Set(State::Failed);
			} else {
				// There was no network yet, the next try is soon.
				static auto Tries = 0;
				if (++Tries <= 6) {
					QTimer::singleShot(
						kRetry,
						QCoreApplication::instance(),
						[] { Check(true); });
				}
			}
		};
		if (reply->error() != QNetworkReply::NoError) {
			fail();
			return;
		}
		const auto parsed = QJsonDocument::fromJson(
			reply->read(4 * 1024 * 1024));
		auto root = parsed.object();
		if (parsed.isArray()) {
			for (const auto &value : parsed.array()) {
				if (!value.toObject().value(u"draft"_q).toBool()) {
					root = value.toObject();
					break;
				}
			}
		}
		auto version = root.value(u"tag_name"_q).toString();
		if (version.startsWith('v')) {
			version = version.mid(1);
		}
		const auto now = QVersionNumber::fromString(
			QString::fromLatin1(kVersion));
		const auto next = QVersionNumber::fromString(version);
		if (next.isNull()) {
			fail();
			return;
		} else if (next <= now) {
			if (!quiet) {
				Set(State::Latest);
			}
			return;
		}
		const auto page = root.value(u"html_url"_q).toString();
		const auto tag = root.value(u"tag_name"_q).toString();
		const auto assets = root.value(u"assets"_q).toArray();
		const auto linkOf = [&](const QString &wanted) {
			for (const auto &value : assets) {
				const auto asset = value.toObject();
				const auto link = asset.value(
					u"browser_download_url"_q).toString();
				if (asset.value(u"name"_q).toString() == wanted
					&& GoodLink(link, page, tag, wanted)) {
					return link;
				}
			}
			return QString();
		};
		for (const auto &value : assets) {
			const auto asset = value.toObject();
			const auto name = asset.value(u"name"_q).toString();
			const auto link = linkOf(name);
			const auto hash = asset.value(u"digest"_q).toString();
			if (name.startsWith(u"Sandgram-Windows-"_q)
				&& name.endsWith(u".zip"_q)
				&& !link.isEmpty()
				&& hash.startsWith(u"sha256:"_q)) {
				Archive() = {
					.link = link,
					.signature = linkOf(name + u".sig"_q),
					.version = version,
					.page = page,
					.hash = QByteArray::fromHex(hash.mid(7).toLatin1()),
				};
				Variable() = Status{
					.state = State::Found,
					.version = version,
				};
				// The program downloads it by itself, once for a version.
				// Only the restart is left to the person.
				static auto Tried = QString();
				if (quiet
					&& Tried != version
					&& HasKeys()
					&& !Archive().signature.isEmpty()) {
					Tried = version;
					Load();
				}
				return;
			}
		}
		fail();
	});
}

// The running program can be renamed on Windows, but not overwritten.
[[nodiscard]] bool Install(const QByteArray &archive) {
	auto file = zlib::FileToRead(archive);
	const auto program = file.readFileContent(
		"Sandgram.exe",
		zlib::kCaseInsensitive,
		kMaxProgram);
	if (file.error() != UNZ_OK
		|| program.size() < 1024 * 1024
		|| !program.startsWith("MZ")) {
		return false;
	}
	const auto fresh = NewProgram();
	{
		QFile::remove(fresh);
		auto out = QFile(fresh);
		if (!out.open(QIODevice::WriteOnly)
			|| out.write(program) != program.size()
			|| !out.flush()) {
			out.close();
			QFile::remove(fresh);
			return false;
		}
	}
	const auto current = cExeDir() + cExeName();
	const auto old = OldProgram();
	QFile::remove(old);
	if (!QFile::rename(current, old)) {
		QFile::remove(fresh);
		return false;
	} else if (!QFile::rename(fresh, current)) {
		QFile::rename(old, current);
		return false;
	}
	return true;
}

void LoadArchive(const Found &found, const QByteArray &signature);

void Load() {
	const auto found = Archive();
	if (found.link.isEmpty() || found.hash.size() != 32) {
		Check(false);
		return;
	} else if (!HasKeys()) {
		Set(State::Loading);
		LoadArchive(found, QByteArray());
		return;
	} else if (found.signature.isEmpty()) {
		// This one is not signed, though it should be.
		if (!GitHubParts(found.page).isEmpty()) {
			QDesktopServices::openUrl(QUrl(found.page));
		}
		return;
	}
	Set(State::Loading);
	auto request = Request(found.signature);
	request.setTransferTimeout(20 * 1000);
	const auto reply = Network()->get(request);
	QObject::connect(reply, &QNetworkReply::finished, reply, [=] {
		reply->deleteLater();
		const auto signature = QByteArray::fromBase64(
			reply->read(1024).trimmed());
		if (reply->error() != QNetworkReply::NoError
			|| !GoodSignature(signature, found.version, found.hash)) {
			LOG(("Sandgram update: the signature is wrong."));
			Set(State::Failed);
			return;
		}
		LoadArchive(found, signature);
	});
}

void LoadArchive(const Found &found, const QByteArray &signature) {
	auto request = Request(found.link);
	// Without a single byte for so long the network is gone.
	request.setTransferTimeout(45 * 1000);
	const auto reply = Network()->get(request);
	QObject::connect(reply, &QNetworkReply::downloadProgress, reply, [=](
			qint64 ready,
			qint64 total) {
		if (ready > kMaxArchive || total > kMaxArchive) {
			reply->abort();
		} else if (total > 0) {
			Set(State::Loading, int(ready * 99 / total));
		}
	});
	QObject::connect(reply, &QNetworkReply::finished, reply, [=] {
		reply->deleteLater();
		if (reply->error() != QNetworkReply::NoError) {
			LOG(("Sandgram update error: %1").arg(reply->errorString()));
			Set(State::Failed);
			return;
		}
		auto bytes = reply->readAll();
		crl::async([=, bytes = std::move(bytes)] {
			// What was really loaded is checked, not what GitHub says.
			const auto hash = QCryptographicHash::hash(
				bytes,
				QCryptographicHash::Sha256);
			const auto good = (hash == found.hash)
				&& (!HasKeys()
					|| GoodSignature(signature, found.version, hash));
			const auto done = good && Install(bytes);
			crl::on_main([=] {
				LOG(("Sandgram update: checked %1, installed %2"
					).arg(Logs::b(good)
					).arg(Logs::b(done)));
				Set(done ? State::Ready : State::Failed);
			});
		});
	});
}

[[nodiscard]] bool HasAccount(const QString &folder) {
	return QFile::exists(folder + u"tdata/key_datas"_q)
		|| QFile::exists(folder + u"tdata/key_data0"_q)
		|| QFile::exists(folder + u"tdata/key_data1"_q);
}

[[nodiscard]] bool CopyFolder(const QString &from, const QString &to) {
	if (!QDir().mkpath(to)) {
		return false;
	}
	const auto list = QDir(from).entryInfoList(
		QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot | QDir::Hidden);
	for (const auto &entry : list) {
		const auto name = entry.fileName();
		if (entry.isSymLink()) {
			continue;
		} else if (entry.isDir()) {
			// Photos and videos are loaded again, they take gigabytes.
			if (name.startsWith(u"user_data"_q)
				|| name == u"emoji"_q
				|| name == u"dumps"_q
				|| name == u"temp"_q) {
				continue;
			} else if (!CopyFolder(entry.filePath(), to + '/' + name)) {
				return false;
			}
		} else if (name != u"working"_q
			&& !QFile::exists(to + '/' + name)
			&& !QFile::copy(entry.filePath(), to + '/' + name)) {
			return false;
		}
	}
	return true;
}

} // namespace

void SetTester(bool tester) {
	if (TesterState() == tester) {
		return;
	}
	TesterState() = tester;
	const auto state = Variable().current().state;
	if (tester && (state == State::Idle || state == State::Latest)) {
		Check(true);
	}
}

void Downloads(Fn<void(std::vector<Release>)> done) {
	auto request = Request(QString::fromLatin1(kReleases));
	request.setTransferTimeout(20000);
	const auto reply = Network()->get(request);
	QObject::connect(reply, &QNetworkReply::finished, reply, [=] {
		reply->deleteLater();
		auto result = std::vector<Release>();
		if (reply->error() == QNetworkReply::NoError) {
			const auto list = QJsonDocument::fromJson(
				reply->read(4 * 1024 * 1024)).array();
			for (const auto &value : list) {
				const auto release = value.toObject();
				auto entry = Release{
					.version = release.value(u"tag_name"_q).toString(),
					.date = TimeId(QDateTime::fromString(
						release.value(u"published_at"_q).toString(),
						Qt::ISODate).toSecsSinceEpoch()),
				};
				for (const auto &item : release.value(
						u"assets"_q).toArray()) {
					const auto asset = item.toObject();
					if (asset.value(u"name"_q).toString().endsWith(
							u".zip"_q)) {
						entry.count += asset.value(
							u"download_count"_q).toInt();
					}
				}
				result.push_back(std::move(entry));
			}
		}
		done(std::move(result));
	});
}

void Start() {
	static auto Started = false;
	if (Started || !qEnvironmentVariableIsEmpty("SANDGRAM_DEMO")) {
		return;
	}
	Started = true;
	const auto application = QCoreApplication::instance();
	QTimer::singleShot(kFirstCheck, application, [=] {
		QFile::remove(OldProgram());
		QFile::remove(NewProgram());
		Check(true);
	});
	const auto timer = new QTimer(application);
	QObject::connect(timer, &QTimer::timeout, application, [] {
		const auto state = Current().state;
		if (state == State::Idle
			|| state == State::Latest
			|| state == State::Found
			|| state == State::Failed) {
			Check(true);
		}
	});
	timer->start(kNextCheck);
}

rpl::producer<Status> Value() {
	return Variable().value();
}

Status Current() {
	return Variable().current();
}

void Next() {
	switch (Current().state) {
	case State::Idle:
	case State::Latest: Check(false); break;
	case State::Found: Load(); break;
	case State::Failed: {
		if (Archive().link.isEmpty()) {
			Check(false);
		} else {
			Load();
		}
	} break;
	case State::Ready: Core::Restart(); break;
	case State::Checking:
	case State::Loading: break;
	}
}

QString Text(const Status &status) {
	switch (status.state) {
	case State::Checking: return Word("Looking for updates", "Ищу обновление");
	case State::Latest: return Word("The latest version", "Последняя версия");
	case State::Found:
		return Word("%1 is out", "Вышла %1").arg(status.version);
	case State::Loading:
		return Word("Loading, %1%", "Скачиваю, %1%").arg(status.percent);
	case State::Ready:
		return Word("%1 is ready", "%1 готова").arg(status.version);
	case State::Failed: return Word("Did not work", "Не получилось");
	case State::Idle: break;
	}
	return u"Sandgram "_q + QString::fromLatin1(kVersion);
}

QString Action(const Status &status) {
	switch (status.state) {
	case State::Idle:
	case State::Latest: return Word("Check", "Проверить");
	case State::Found: return Word("Update", "Обновить");
	case State::Ready: return Word("Restart", "Перезапустить");
	case State::Failed: return Word("Again", "Ещё раз");
	case State::Checking:
	case State::Loading: break;
	}
	return QString();
}

QString DataFolder(const QString &exe, const QString &home) {
	if (home.isEmpty() || QDir(exe) == QDir(home)) {
		return QString();
	} else if (HasAccount(home)) {
		return home;
	}
	// The newest account from this folder or from a folder nearby.
	auto best = HasAccount(exe) ? exe : QString();
	if (best.isEmpty()) {
		auto parent = QDir(exe);
		auto time = QDateTime();
		if (parent.cdUp()) {
			const auto list = parent.entryInfoList(
				QDir::Dirs | QDir::NoDotAndDotDot | QDir::NoSymLinks);
			for (const auto &entry : list) {
				const auto folder = entry.filePath() + '/';
				const auto key = QFileInfo(folder + u"tdata/key_datas"_q);
				if (key.exists()
					&& QFile::exists(folder + u"Sandgram.exe"_q)
					&& (!time.isValid() || key.lastModified() > time)) {
					best = folder;
					time = key.lastModified();
				}
			}
		}
	}
	if (best.isEmpty()) {
		return QDir().mkpath(home) ? home : QString();
	}
	const auto temp = home + u"tdata_moving"_q;
	QDir(temp).removeRecursively();
	if (QDir().mkpath(home)
		&& CopyFolder(best + u"tdata"_q, temp)
		&& (QDir(home + u"tdata"_q).removeRecursively()
			|| !QDir(home + u"tdata"_q).exists())
		&& QDir().rename(temp, home + u"tdata"_q)) {
		return home;
	}
	QDir(temp).removeRecursively();
	return (best == exe) ? QString() : home;
}

} // namespace SandUpdate
