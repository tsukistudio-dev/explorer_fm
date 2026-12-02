#include "../src/fileops.h"
#include "../src/dirmodel.h"
#include <cstdio>
static int fails = 0, passes = 0;
#define CHECK(c) do{ printf("L%d ", __LINE__); if(c){passes++;} else {fails++; printf("FAIL line %d: %s\n", __LINE__, #c);} }while(0)
static void wr(const QString &p, const QByteArray &d) { QDir().mkpath(QFileInfo(p).absolutePath()); QFile f(p); f.open(QIODevice::WriteOnly); f.write(d); }
static QByteArray rd(const QString &p) { QFile f(p); f.open(QIODevice::ReadOnly); return f.readAll(); }
static void wait(FileOps &o) { for (int i = 0; i < 400 && o.busy(); i++) QThread::msleep(10), qApp->processEvents(); QThread::msleep(50); qApp->processEvents(); }
int main(int argc, char **argv) { setvbuf(stdout, nullptr, _IONBF, 0);
    QTemporaryDir td; qputenv("XDG_DATA_HOME", (td.path() + "/xdg").toLocal8Bit());
    QApplication app(argc, argv); FileOps o(nullptr);
    QString R = td.path() + "/r"; QDir().mkpath(R + "/a"); QDir().mkpath(R + "/b");
    wr(R + "/a/f.txt", "A"); wr(R + "/b/f.txt", "B"); wr(R + "/a/g.txt", "G");
    // copy, keep both
    o.setConflictPolicy(FileOps::KeepBoth); o.paste({R + "/a/f.txt"}, R + "/b", false); wait(o);
    CHECK(rd(R + "/b/f.txt") == "B"); CHECK(QDir(R + "/b").entryList(QDir::Files).size() == 2);
    // replace: original goes to trash, never lost
    o.setConflictPolicy(FileOps::Replace); o.paste({R + "/a/f.txt"}, R + "/b", false); wait(o);
    CHECK(rd(R + "/b/f.txt") == "A"); CHECK(QDir(trashFilesDir()).entryList(QDir::Files).size() >= 1);
    // skip
    wr(R + "/b/g.txt", "OLD"); o.setConflictPolicy(FileOps::Skip); o.paste({R + "/a/g.txt"}, R + "/b", false); wait(o);
    CHECK(rd(R + "/b/g.txt") == "OLD");
    // move + undo + redo
    o.setConflictPolicy(-1); wr(R + "/a/m.txt", "M"); o.paste({R + "/a/m.txt"}, R + "/b", true); wait(o);
    CHECK(!QFile::exists(R + "/a/m.txt")); CHECK(QFile::exists(R + "/b/m.txt"));
    o.undo(); wait(o); CHECK(QFile::exists(R + "/a/m.txt")); CHECK(!QFile::exists(R + "/b/m.txt"));
    o.redo(); wait(o); CHECK(QFile::exists(R + "/b/m.txt")); CHECK(!QFile::exists(R + "/a/m.txt"));
    // rename + undo, name collision refused
    o.rename(R + "/b/m.txt", "n.txt"); wait(o); CHECK(QFile::exists(R + "/b/n.txt"));
    o.undo(); wait(o); CHECK(QFile::exists(R + "/b/m.txt"));
    int failedCount = 0; QObject::connect(&o, &FileOps::failed, [&](const QString &) { failedCount++; });
    o.rename(R + "/b/m.txt", "g.txt"); wait(o); CHECK(failedCount == 1); CHECK(rd(R + "/b/g.txt") == "OLD");
    // trash + undo + restore
    wr(R + "/t.txt", "T"); o.trash({R + "/t.txt"}); wait(o); CHECK(!QFile::exists(R + "/t.txt"));
    o.undo(); wait(o); CHECK(rd(R + "/t.txt") == "T");
    o.redo(); wait(o); CHECK(!QFile::exists(R + "/t.txt"));
    o.undo(); wait(o); CHECK(QFile::exists(R + "/t.txt"));
    // folder copy with tree + symlink
    QDir().mkpath(R + "/tree/sub"); wr(R + "/tree/sub/x", "X"); QFile::link("sub/x", R + "/tree/lnk");
    o.paste({R + "/tree"}, R + "/b", false); wait(o);
    CHECK(rd(R + "/b/tree/sub/x") == "X"); 
#ifndef Q_OS_WIN
    CHECK(QFileInfo(R + "/b/tree/lnk").isSymLink());
#endif
    // duplicate, newFolder
    o.duplicate({R + "/a/g.txt"}); wait(o); CHECK(QDir(R + "/a").entryList({"g*"}, QDir::Files).size() == 2);
    o.newFolder(R + "/a"); wait(o); CHECK(QDir(R + "/a/New folder").exists());
    o.newFolder(R + "/a"); wait(o); CHECK(QDir(R + "/a").entryList({"New folder*"}, QDir::Dirs).size() == 2);
    // permanent delete
    o.deletePermanently({R + "/a/g.txt"}); wait(o); CHECK(!QFile::exists(R + "/a/g.txt"));
    // move into itself must not destroy data
    o.paste({R + "/tree"}, R + "/tree/sub", true); wait(o); CHECK(rd(R + "/tree/sub/x") == "X");
    // live watcher: external create / delete / rename reflected without reload
    DirModel dm; QDir().mkpath(R + "/w"); wr(R + "/w/one", "1"); dm.setRoot(R + "/w");
    auto spin = [&](int ms) { QElapsedTimer t; t.start(); while (t.elapsed() < ms) { qApp->processEvents(); QThread::msleep(10); } };
    spin(1500); CHECK(dm.rowCount() == 1);
    wr(R + "/w/two", "2"); spin(2000); CHECK(dm.rowOfPath(R + "/w/two") >= 0);
    QFile::remove(R + "/w/one"); spin(2000); CHECK(dm.rowOfPath(R + "/w/one") < 0);
    QFile::rename(R + "/w/two", R + "/w/three"); spin(2000); CHECK(dm.rowOfPath(R + "/w/three") >= 0 && dm.rowCount() == 1);
    // archives via external tools
#ifdef Q_OS_WIN
    QProcess pz; pz.setWorkingDirectory(R); pz.start("tar", {"-a", "-cf", "z.zip", "tree"}); pz.waitForFinished();
    QDir().mkpath(R + "/ex"); QProcess::execute("tar", {"-xf", R + "/z.zip", "-C", R + "/ex"});
#else
    QProcess::execute("zip", {"-r", "-q", R + "/z.zip", "tree"});
    QProcess pz; pz.setWorkingDirectory(R); pz.start("zip", {"-r", "-q", "z.zip", "tree"}); pz.waitForFinished();
    QDir().mkpath(R + "/ex"); QProcess::execute("unzip", {"-n", "-q", R + "/z.zip", "-d", R + "/ex"});
#endif
    CHECK(rd(R + "/ex/tree/sub/x") == "X");
    printf("passed %d failed %d\n", passes, fails); return fails != 0;
}
