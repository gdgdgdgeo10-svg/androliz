#pragma once
#include <QtCore>
#include <functional>
#include <atomic>

// Stable packages listed in Google's repository2-1.xml and sys-img2-1.xml.
// Pin the exact archive size and published digest before extracting anything.
namespace Setup {
struct Package {
    QString name, url, sha1, folder, marker;
    qint64 size;
};
inline QList<Package> packages() {
    return {
#ifdef Q_OS_WIN
        {"ADB", "platform-tools_r37.0.3-win.zip", "7fea85bc18d0480bc81d3603952d666f49496e5a", "platform-tools","adb.exe",8188601},
        {"Android Emulator","emulator-windows_x64-16970787.zip","7599293267e61ce67423f87848ff8219da09258b","emulator","emulator.exe",456613348},
#else
        {"ADB","platform-tools_r37.0.3-linux.zip","e1579b288a7ae4e9bc28dedec6a154d78b3c04ed","platform-tools","adb",9571024},
        {"Android Emulator","emulator-linux_x64-16970787.zip","5f7314368fc6c05c937f6991bb4106214dc389e7","emulator","emulator",350068887},
#endif
        {"Android 15","sys-img/google_apis_playstore/x86_64-35_r09.zip","2f0054868e6aab3c098acd3decba17a82aed4176",
         "system-images/android-35/google_apis_playstore/x86_64","system.img",1762061559}
    };
}
inline QString avdHome() {
    auto base = qEnvironmentVariable("ANDROID_USER_HOME",QDir::homePath()+"/.android");
    return QDir::fromNativeSeparators(qEnvironmentVariable("ANDROID_AVD_HOME",base+"/avd"));
}
// The root AVD .ini can refer to an existing content directory on another disk.
// Read the plain INI value without QSettings' escaping of native paths.
inline QString profileDir(const QString &name) {
    const auto home=avdHome();
    QFile ini(QDir(home).filePath(name+".ini"));
    if(ini.open(QIODevice::ReadOnly|QIODevice::Text)) {
        QTextStream reader(&ini);
        while(!reader.atEnd()) {
            const auto line=reader.readLine();
            const auto pos=line.indexOf('=');
            if(pos<0 || line.left(pos).trimmed()!="path") continue;
            const auto path=QDir::fromNativeSeparators(line.mid(pos+1).trimmed());
            if(QDir::isAbsolutePath(path) && QFileInfo(path).isDir())
                return QDir::cleanPath(path);
            break;
        }
    }
    return QDir(home).filePath(name+".avd");
}
inline bool save(const QString &path, const QByteArray &data) {
    QSaveFile f(path);
    return f.open(QIODevice::WriteOnly) && f.write(data)==data.size() && f.commit();
}
inline QString deviceName(int disk) {
    return disk==6 ? QStringLiteral("androliz_play_35") : QString("androliz_play_35_%1G").arg(disk);
}
inline bool play(const QString &name) {
    return name=="androliz_play_35" || name.contains(QRegularExpression("^androliz_play_35_[0-9]+G$"));
}
inline QString createDevice(int disk=6) {
    if(disk<6 || disk>128) return "Недопустимый размер диска";
    const auto name=deviceName(disk);
    const QString home=avdHome(), path=home+"/"+name+".avd", ini=home+"/"+name+".ini";
    if (QFileInfo::exists(ini))
        return {}; // Never overwrite an existing AVD.
    if (!QDir().mkpath(home) || !QDir().mkdir(path))
        return "Не удалось создать папку устройства. Проверьте " + path;
    QByteArray config =
        "AvdId=androliz_play_35\navd.ini.displayname=androliz_play_35\nabi.type=x86_64\nhw.cpu.arch=x86_64\n"
        "hw.cpu.ncore=2\nhw.ramSize=1280\nvm.heapSize=192\nhw.lcd.width=480\nhw.lcd.height=854\n"
        "hw.lcd.vsync=30\nhw.lcd.density=220\nhw.keyboard=yes\nhw.mainKeys=no\nhw.gpu.enabled=yes\nhw.gpu.mode=auto\n"
        "hw.camera.back=none\nhw.camera.front=none\nshowDeviceFrame=no\ndisk.dataPartition.size=6G\n"
        "image.sysdir.1=system-images/android-35/google_apis_playstore/x86_64/\n"
        "tag.id=google_apis_playstore\ntag.display=Google Play\nPlayStore.enabled=true\n";
    config.replace("androliz_play_35",name.toUtf8());
    config.replace("size=6G","size="+QByteArray::number(disk)+"G");
    if (!save(path+"/config.ini",config) ||
        !save(ini,"avd.ini.encoding=UTF-8\npath="+QDir::toNativeSeparators(path).toUtf8()+"\ntarget=android-35\n")) {
        QFile::remove(path+"/config.ini");
        QDir().rmdir(path);
        return "Не удалось записать настройки устройства в " + home;
    }
    return {};
}

using Report=std::function<void(QString)>;
inline QString install(QString root,std::atomic_bool &cancel,Report report) {
    const QString cache=root+"/.androliz-cache";
    if (!QDir().mkpath(cache)) return "Нет доступа для записи в "+root;
    QLockFile lock(cache+"/install.lock");
    if (!lock.tryLock()) return "Установка уже запущена в другом окне.";
#ifdef Q_OS_WIN
    const auto tools=qEnvironmentVariable("SystemRoot")+"/System32/";
    const auto curl=tools+"curl.exe", tar=tools+"tar.exe";
#else
    const QString curl="/usr/bin/curl", tar="/usr/bin/bsdtar";
#endif
    const QString stopped="Установка остановлена. Повторите её для продолжения.";
    for (auto p:packages()) {
        if (cancel) return stopped;
        QString dest=root+"/"+p.folder;
        if (QFileInfo::exists(dest+"/"+p.marker)) continue;
        if (QFileInfo::exists(dest))
            return "Папка неполная. Чтобы сохранить ваши данные, установка остановлена. Выберите другой SDK или проверьте "+dest;
        QString part=cache+"/"+(p.marker=="system.img"?"play-":"")+p.url.section('/',-1)+".part";
        auto progress=[&]{
            report(p.name+" · "+QString::number(QFileInfo(part).size()/1048576)+" / "+QString::number(p.size/1048576)+" МиБ");
        };
        auto execute=[&](QString program,QStringList args,bool download)->QString {
            QProcess child;
            child.start(program,args);
            if(!child.waitForStarted()) return program+" — "+child.errorString();
            while(!child.waitForFinished(700) && child.state()!=QProcess::NotRunning) {
                if(cancel) { child.kill(); child.waitForFinished(); return stopped; }
                if(download) progress();
            }
            if(child.exitStatus()==QProcess::NormalExit && child.exitCode()==0) return {};
            return program+" — "+QString::fromLocal8Bit(child.readAllStandardError()).right(700);
        };
        if (QFileInfo(part).size()>p.size) QFile::remove(part);
        for(int attempt=0;QFileInfo(part).size()<p.size;++attempt) {
            if(cancel) return stopped;
            progress();
            auto error=execute(curl,{"-q","--proto","=https","-fsSL","--connect-timeout","25",
                "--speed-limit","1024","--speed-time","45","-C","-","-o",part,
                "https://dl.google.com/android/repository/"+p.url},true);
            if(cancel) return stopped;
            if(error.isEmpty()) break;
            if(attempt>=9) return error+"\nНажмите «Установить Google Play» для докачки.";
            report("Повтор подключения · "+p.name);
            QThread::sleep(2);
        }
        report("Проверка · "+p.name);
        QFile input(part);
        QCryptographicHash hash(QCryptographicHash::Sha1);
        if (!input.open(QIODevice::ReadOnly)) return input.errorString();
        while(!input.atEnd()) {
            if(cancel) return stopped;
            auto chunk=input.read(1024*1024);
            if(chunk.isEmpty()) return input.errorString();
            hash.addData(chunk);
        }
        input.close();
        if(input.size()!=p.size || hash.result().toHex()!=p.sha1.toLatin1()) {
            QFile::remove(part);
            return "Повреждён архив "+p.name+". Повторите установку.";
        }
        report("Распаковка · "+p.name);
        QTemporaryDir tmp(cache+"/unpack-XXXXXX");
        if(!tmp.isValid()) return tmp.errorString();
        auto error=execute(tar,{"-xf",part,"-C",tmp.path()},false);
        if(!error.isEmpty()) return error;
        if(cancel) return stopped;
        auto staged=tmp.path()+"/"+p.folder.section('/',-1);
        if(!QFileInfo::exists(staged+"/"+p.marker) || !QDir().mkpath(QFileInfo(dest).absolutePath())
           || !QDir().rename(staged,dest)) return "Не удалось установить "+p.name+" в "+dest;
        QFile::remove(part);
    }
    return createDevice();
}
}
