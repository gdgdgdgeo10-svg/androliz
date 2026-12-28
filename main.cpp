#include <QtWidgets>
#include "setup.h"
#include "library.h"
#include "display.h"
#include "style.h"
#include "web.h"
#include <QtConcurrent/QtConcurrentRun>

static QString binary(QString path) {
#ifdef Q_OS_WIN
    path += ".exe";
#endif
    return path;
}

static QString defaultSdk() {
    auto root = qEnvironmentVariable("ANDROID_HOME", qEnvironmentVariable("ANDROID_SDK_ROOT"));
#ifdef Q_OS_WIN
    if (root.isEmpty()) root = qEnvironmentVariable("LOCALAPPDATA") + "/Android/Sdk";
#else
    if (root.isEmpty()) root = QDir::homePath() + "/Android/Sdk";
#endif
    return QSettings().value("sdk", root).toString();
}

class androliz : public QWidget {
    QLineEdit *sdk = new QLineEdit(defaultSdk());
    QComboBox *devices = new Style::DeviceMenu, *gpu = new Style::DeviceMenu;
    QSpinBox *ram = new Style::MemoryBox, *cores = new Style::MemoryBox;
    QComboBox *storage = new Style::DeviceMenu;
    QPushButton *useDisk = new QPushButton("Выбрать диск");
    QFutureWatcher<bool> wallpaper;
    QString wallpaperDevice;
    bool autoPending = !QCoreApplication::arguments().contains("--smoke-test");
    bool managed() const {
        return Setup::play(devices->currentText()) || devices->currentText()=="androliz_35";
    }
    void applyWallpaper() {
        if(!online || !managed() || wallpaper.isRunning() ||
           QSettings().value("eclipse/"+devices->currentText()).toBool()) return;
        wallpaperDevice=devices->currentText();
        wallpaper.setFuture(QtConcurrent::run(Library::setWallpaper,adb(),serial,wallpaperDevice));
    }
    QCheckBox *cold = new QCheckBox("Холодный старт");
    QCheckBox *night = new QCheckBox("Тёмная тема Android в профилях androliz");
    void applyTheme() {
        if(!online || serial.isEmpty() || !managed()) return;
        const auto key="appliedNight/"+devices->currentText();
        const auto value=night->isChecked()?"yes":"no";
        if(QSettings().value(key).toString()==value) return;
        auto job=new QProcess(this);
        connect(job,&QProcess::finished,this,[this,job,key,value](int code,QProcess::ExitStatus exit){
            if(code || exit!=QProcess::NormalExit) note("Не удалось переключить тему Android.");
            else QSettings().setValue(key,value);
            job->deleteLater();
        });
        job->start(adb(),{"-s",serial,"shell","cmd","uimode","night",night->isChecked()?"yes":"no"});
    }
    QPlainTextEdit *log = new QPlainTextEdit;
    QLabel *status = new QLabel;
    QPushButton *launch = new QPushButton;
    QPushButton *install = new QPushButton("Установить APK");
    QFutureWatcher<QString> installer;
    std::atomic_bool cancelled{false};
    bool installing = false;
    bool first = !QCoreApplication::arguments().contains("--smoke-test");
    void firstLaunch() {
        if (!first) return;
        first=false;
        if (!devices->count() || !QFileInfo::exists(adb()))
            QTimer::singleShot(0,this,[this]{ setup(); });
    }
    QWidget *panel = new QWidget;
    QProcess proc;
    QTimer stopWatchdog;
    bool stopTimedOut=false;
    enum class StopCheck { None, Pending, Scanning };
    StopCheck stopCheck=StopCheck::None;
    std::function<void(QString)> then;
    QString output;
    QString root() const { return QDir::fromNativeSeparators(sdk->text().trimmed()); }
    QString emulator() const { return binary(root()+"/emulator/emulator"); }
    QString adb() const { return binary(root()+"/platform-tools/adb"); }
    QProcessEnvironment environment() const {
        auto env = QProcessEnvironment::systemEnvironment();
        env.insert("ANDROID_HOME", QDir::toNativeSeparators(root()));
        env.insert("ANDROID_SDK_ROOT", QDir::toNativeSeparators(root()));
        return env;
    }
    void note(QString text) {
        log->appendPlainText(text);
        log->verticalScrollBar()->setValue(log->verticalScrollBar()->maximum());
    }
    AndroidScreen *screen=new AndroidScreen;
    QWidget *side=new QWidget;
    QPushButton *market=new QPushButton("  Google Play");
    QDialog *options = new QDialog(this);
    QListWidget *grid = new QListWidget;
    QLineEdit *search = new QLineEdit;
    QCheckBox *all = new QCheckBox("Все приложения");
    QLabel *state = new QLabel, *empty = new QLabel;
    QWidget *keys = new QWidget;
    QFutureWatcher<Library::Result> scan;
    QString serial, pending, apk;
    QString idleProbeSerial;
    QStringList apps;
    QTimer clock;
    QElapsedTimer boot;
    bool online=false, stopping=false;
    QString bootConfig;
    QElapsedTimer shutdown;
    QString profileDir() const {
        return Setup::profileDir(devices->currentText());
    }
    void waitForShutdown() {
        if(QFileInfo::exists(profileDir()+"/hardware-qemu.ini.lock") && shutdown.elapsed()<75000) {
            QTimer::singleShot(400,this,[this]{waitForShutdown();});
            return;
        }
        stopping=false;
        status->setText(shutdown.elapsed()>=75000 ? "Проверьте журнал остановки" : "Android остановлен");
        clock.setInterval(15000);
        controls();
    }
    quint64 generation=0;
    bool launchPlay=false;
    QString cacheKey() const { return "apps/"+devices->currentText(); }
    void controls() {
        bool busy=bool(then)||installing||stopping||stopCheck!=StopCheck::None;
        bool active=!serial.isEmpty()||boot.isValid();
        bool waiting=!online && (active || (autoPending && devices->count()>0));
        screen->setWaiting(waiting);
        useDisk->setEnabled(!active && !busy && Setup::play(devices->currentText()));
        bool available=devices->currentIndex()>=0 && QFileInfo::exists(adb());
        panel->setEnabled(!busy);
        screen->attach(online?devices->currentText():QString());
        market->setEnabled(!busy && !boot.isValid() && (!active || online));
        launch->setIcon(Style::icon(active?"stop":"start",QColor("#ffffff")));
        launch->setVisible(!available || active);
        launch->setText(!available?"Установить Android":"Остановить");
        launch->setEnabled(!busy && (!active||!serial.isEmpty()));
        devices->setEnabled(!busy && !active);
        install->setEnabled(!busy && available && !boot.isValid() && (!active||online));
        keys->setEnabled(!busy && online);
        grid->setEnabled(!busy && (!active||online));
        state->setText(stopping?"Остановка…":installing?"Установка":online?"●  В сети":waiting?"Запуск…":"Не в сети");
        state->setStyleSheet(online?"color:#eeeeee":"color:#a7a7a7");
    }
    void showApps() {
        grid->clear();
        const QStringList main={"com.android.chrome","com.android.settings","com.android.camera2",
            "com.google.android.documentsui","com.google.android.deskclock"};
        auto custom=QSettings().value(cacheKey()+"/installed").toStringList();
        QStringList shown;
        for(auto package:apps) {
            if(package=="com.android.vending")continue;
            QString title=Library::label(package);
            if(!all->isChecked() && search->text().isEmpty() && !custom.contains(package)
               && !main.contains(package) && apps.size()>5) continue;
            if(!title.contains(search->text(),Qt::CaseInsensitive) &&
               !package.contains(search->text(),Qt::CaseInsensitive)) continue;
            shown<<package;
        }
        std::sort(shown.begin(),shown.end(),[&](QString a,QString b){
            if(custom.contains(a)!=custom.contains(b)) return custom.contains(a);
            return Library::label(a).localeAwareCompare(Library::label(b))<0;
        });
        for(auto package:shown) {
            auto title=Library::label(package);
            auto item=new QListWidgetItem(QIcon(Library::icon(package.section('.',-1),title)),title,grid);
            item->setData(Qt::UserRole,package);
            item->setToolTip(title+" · "+package);
            item->setTextAlignment(Qt::AlignLeft|Qt::AlignVCenter);
        }
        empty->setText(!apps.isEmpty()?"По вашему запросу ничего не найдено":
            online?"Читаем список приложений…":"Приложения появятся после загрузки Android");
        empty->setVisible(grid->count()==0);
        grid->setVisible(grid->count()!=0);
    }
    void scanDevice(bool forIdleStop=false) {
        if(stopping||scan.isRunning()||then||installing||devices->currentText().isEmpty()||
           (stopCheck==StopCheck::None && !QFileInfo::exists(adb()))) return;
        if(stopCheck==StopCheck::Pending) stopCheck=StopCheck::Scanning;
        idleProbeSerial=forIdleStop?serial:QString();
        scan.setFuture(QtConcurrent::run(Library::detect,adb(),devices->currentText()));
    }
    QPointer<QProcess> listing;
    void readApps() {
        if(!online || installing) return;
        if(listing) listing->kill();
        auto job=new QProcess(this);
        listing=job;
        const auto session=generation;
        connect(job,&QProcess::finished,this,[this,job,session](int code,QProcess::ExitStatus exit){
            job->deleteLater();
            if(listing!=job || !online || session!=generation) return;
            listing=nullptr;
            QStringList found,custom;
            const auto result=QString::fromUtf8(job->readAllStandardOutput());
            for(auto line:result.split('\n')){
                if(line.startsWith("package:")){custom<<line.mid(8).trimmed();continue;}
                auto name=line.section('/',0,0).trimmed();
                if(line.contains('/') && name.contains(QRegularExpression("^[a-zA-Z0-9_]+([.][a-zA-Z0-9_]+)+$"))
                   && !found.contains(name)) found<<name;
            }
            if(code || exit!=QProcess::NormalExit || found.isEmpty()){
                note("Список приложений недоступен. Повторите обновление.");return;
            }
            apps=found;
            QSettings().setValue(cacheKey()+"/installed",custom);
            QSettings().setValue(cacheKey(),apps);
            showApps();
            if(!then) status->setText("Перетащите APK в окно для установки");
        });
        connect(job,&QProcess::errorOccurred,job,[job](QProcess::ProcessError error){
            if(error==QProcess::FailedToStart) job->deleteLater();
        });
        QTimer::singleShot(30000,job,[job]{if(job->state()!=QProcess::NotRunning) job->kill();});
        job->start(adb(),{"-s",serial,"shell","pm list packages -3 && cmd package query-activities "
                    "--brief --components -a android.intent.action.MAIN -c android.intent.category.LAUNCHER"});
    }
    void deliver() {
        if(!online || then || installing || stopCheck!=StopCheck::None) return;
        if(!apk.isEmpty()) {
            auto path=std::exchange(apk,QString());
            run(adb(),{"-s",serial,"install","-r",path},[this](QString result){
                if(result.contains("Success")) readApps();
                else status->setText("APK не установлен · проверьте журнал");
            });
        } else if(!pending.isEmpty()) {
            auto package=std::exchange(pending,QString());
            run(adb(),{"-s",serial,"shell","am","start","-a","android.intent.action.MAIN",
                       "-c","android.intent.category.LAUNCHER","-p",package},[this,package](QString out){
                status->setText(out.contains("Error")?"Не удалось запустить приложение":Library::label(package)+" · открыто в Android");
            });
        } else readApps();
    }
    void addApk(QString path) {
        if(path.isEmpty() || !install->isEnabled()) return;
        apk=path;
        if(online) deliver(); else start();
    }
    void changeEvent(QEvent *event) override {
        QWidget::changeEvent(event);
        if(event->type()==QEvent::WindowStateChange){
            screen->pause(isMinimized());
            if(!isMinimized())scanDevice();
        }
    }
    void resizeEvent(QResizeEvent *event) override {
        QWidget::resizeEvent(event);
        bool small=height()<540 || width()<710;
        side->setFixedWidth(small?225:278);
        int pad=small?10:19;
        side->layout()->setContentsMargins(pad,pad,pad,pad);
        side->layout()->setSpacing(small?4:10);
        grid->setIconSize(small?QSize(26,26):QSize(34,34));
        search->setVisible(height()>=425);
        state->setVisible(width()>=690);
        status->setVisible(height()>410||installing);
    }
    void dragEnterEvent(QDragEnterEvent *e) override {
        auto urls=e->mimeData()->urls();
        if(install->isEnabled() && urls.size()==1 && urls.first().isLocalFile() &&
           urls.first().toLocalFile().endsWith(".apk",Qt::CaseInsensitive)) e->acceptProposedAction();
    }
    void dropEvent(QDropEvent *e) override {
        if(!e->mimeData()->urls().isEmpty()) {
            addApk(e->mimeData()->urls().first().toLocalFile());
            e->acceptProposedAction();
        }
    }
    void read() {
        auto part = QString::fromLocal8Bit(proc.readAllStandardOutput());
        output += part;
        part += QString::fromLocal8Bit(proc.readAllStandardError());
        if (!part.isEmpty()) note(part.trimmed());
    }
    void finish(bool ok) {
        if (!then) return;
        stopWatchdog.stop();
        const bool verifyStop=std::exchange(stopTimedOut,false) && !ok;
        if(verifyStop) stopCheck=StopCheck::Pending;
        read();
        auto callback = std::exchange(then, {});
        controls();
        status->setText(ok ? "" : "Ошибка · подробности в параметрах");
        if (ok) callback(output);
        else note("Команда не выполнена. Проверьте журнал и путь к SDK.");
        // A timed-out client may already have delivered the stop request.
        // Re-scan before any retry, never act on the old serial alone.
        if(verifyStop) scanDevice();
    }
    void run(QString file, QStringList args, std::function<void(QString)> callback = [](QString){}, int timeout=0) {
        if (then || installing || stopCheck!=StopCheck::None) return;
        if (!QFileInfo(file).isFile()) {
            note("Файл не найден — " + file);
            return;
        }
        note("› " + QFileInfo(file).fileName() + " " + args.join(' '));
        output.clear();
        then = std::move(callback);
        controls();
        status->setText("Выполняется…");
        proc.setProcessEnvironment(environment());
        proc.setWorkingDirectory(QFileInfo(file).absolutePath());
        if(timeout>0) stopWatchdog.start(timeout);
        proc.start(file, args);
        proc.closeWriteChannel();
    }
    void refresh() {
        devices->clear();
        showApps();
        controls();
        if (!QFileInfo::exists(emulator())) {
            status->setText("Нужен Android SDK");
            note("Установите Android с Google Play или выберите существующий SDK.");
            firstLaunch();
            return;
        }
        run(emulator(), {"-list-avds"}, [this](QString list){
            QSignalBlocker block(devices);
            for (auto line : list.split('\n')) {
                line = line.trimmed();
                if (line.contains(QRegularExpression("^[A-Za-z0-9._-]+$"))) devices->addItem(line);
            }
            if (devices->count()) {
                int index=devices->findText(QSettings().value("device").toString());
                if(index<0) index=devices->findText("androliz_play_35");
                block.unblock();
                devices->setCurrentIndex(-1);
                devices->setCurrentIndex(qMax(0,index));
            }
            controls();
            firstLaunch();
            scanDevice();
        });
    }
    void setup() {
        if (then || installing) return;
        if(boot.isValid()||!serial.isEmpty()){QMessageBox::information(this,"Google Play","Перед установкой остановите Android.");return;}
        QMessageBox box(QMessageBox::Question, "Установка Android 15",
            "androliz скачает с серверов Google недостающие компоненты Android Emulator, "
            "ADB и официальный образ Android 15 с Google Play (до 2,3 ГБ) и создаст устройство androliz_play_35.<br><br>"
            "Папка SDK — "+root().toHtmlEscaped()+
            "<br>Рекомендуется 12 ГБ свободного места.<br><br>"
            "Принимаете <a href='https://developer.android.com/studio/terms'>условия Android SDK</a> "
            "и хотите начать установку?", QMessageBox::Yes|QMessageBox::No,this);
        box.setTextFormat(Qt::RichText);
        box.setTextInteractionFlags(Qt::TextBrowserInteraction);
        box.button(QMessageBox::Yes)->setText("Принять и установить");
        box.button(QMessageBox::No)->setText("Позже");
        box.setDefaultButton(QMessageBox::No);
        if (box.exec()!=QMessageBox::Yes) return;
        installing=true;
        status->show();
        cancelled=false;
        controls();
        note("Подготовка Android 15 · "+root());
        installer.setFuture(QtConcurrent::run([this,path=root()]{
            return Setup::install(path,cancelled,[this](QString msg){
                QMetaObject::invokeMethod(this,[this,msg]{
                    if(installing) status->setText(msg);
                },Qt::QueuedConnection);
            });
        }));
    }
    void start() {
        if (stopping || boot.isValid() || devices->currentIndex()<0 || installing || then || !serial.isEmpty()) return;
        QStringList args{"-no-window","-grpc-use-token","-avd",devices->currentText(),"-memory",QString::number(ram->value()),
                         "-cores",QString::number(cores->value()),"-gpu",gpu->currentText()};
        if (ram->value()<2560)
            args << "-lowram" << "-no-boot-anim" << "-feature" << "-Vulkan";
        const QString key="quickBoot/"+devices->currentText();
        const auto content=profileDir();
        const QStorageInfo disk(content);
        const bool enoughSpace=!disk.isValid() || disk.bytesAvailable()>(ram->value()+512LL)*1048576;
        bootConfig.clear();
        if(managed() && enoughSpace){
            bootConfig=args.join(' ');
            // Never reuse a snapshot after a failed launch or hardware change.
            const bool restore=!cold->isChecked() && QSettings().value(key).toString()==bootConfig
                && QFileInfo::exists(content+"/snapshots/default_boot/snapshot.pb");
            if(!restore) args << "-no-snapshot-load";
            note(restore?"Быстрый запуск из снимка":"Холодный старт · снимок сохранится при остановке");
        } else if(ram->value()<2560 || !enoughSpace) args << "-no-snapshot";
        else if(cold->isChecked()) args << "-no-snapshot-load";
        QProcess vm;
        vm.setProgram(emulator());
        vm.setArguments(args);
        auto env=environment();
        // On slower disks a compressed snapshot can exceed the SDK's 20 s default.
        if(managed() && !env.contains("ANDROID_EMULATOR_WAIT_TIME_BEFORE_KILL"))
            env.insert("ANDROID_EMULATOR_WAIT_TIME_BEFORE_KILL","60");
        vm.setProcessEnvironment(env);
        auto dir = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
        QDir().mkpath(dir);
        auto path = dir+"/emulator.log";
        vm.setStandardOutputFile(path,QIODevice::Append);
        vm.setProcessChannelMode(QProcess::MergedChannels);
        if (vm.startDetached()) {
            owned=true;
            if(managed()) QSettings().remove(key);
            boot.start(); clock.setInterval(1500); controls(); screen->setFocus();
            note("Запуск "+devices->currentText()+" · "+path);
            status->setText(QString("%1 яд.  ·  %2 МБ ОЗУ").arg(cores->value()).arg(ram->value()));
        } else {pending.clear(); apk.clear(); status->setText(vm.errorString());}
    }
    void completeStop() {
        pending.clear(); apk.clear(); online=false; serial.clear(); boot.invalidate();
        owned=false; stopping=true; shutdown.start(); controls();
        status->setText("Завершение работы Android…");
        waitForShutdown();
    }
    void stopDevice(const QString &id) {
        // Allow the emulator time to save its Quick Boot snapshot. Kill only
        // the ADB client if it stops responding, not the emulator itself.
        run(adb(),{"-s",id,"emu","kill"},[this](QString){completeStop();},webIdleTest?6000:90000);
    }
    const bool webMode=qApp->arguments().contains("--web");
    bool requested=false,owned=false;
    const bool webIdleTest=qApp->arguments().contains("--web-idle-test");
    const int webIdleInterval=webIdleTest?5000:10*60*1000;
    const int webIdleRetry=webIdleTest?500:5000;
    const int bootDeadline=webIdleTest?10000:240000;
    QTimer idle,releaseTouch;
    double px=0,py=0;
    WebServer server;
    QJsonObject webAction(QJsonObject msg,QByteArray &jpeg) {
        const auto op=msg["op"].toString();
        if(op=="frame" || op=="start"){
            idleProbeSerial.clear();
            idle.start(webIdleInterval);
            if(!requested && !stopping && !then && stopCheck==StopCheck::None){
                requested=true;
                autoPending=true;
                refresh();
            }else if(op=="start" && !stopping && !then && stopCheck==StopCheck::None && !boot.isValid()){
                autoPending=true;
                if(devices->count()) scanDevice();else refresh();
            }
        }
        if(op=="stop" && !serial.isEmpty() && !stopping && !then)stopDevice(serial);
        const bool live=online && screen->live() && !stopping;
        if(live){
            if(op=="frame"){
                const auto &image=screen->pixels();
                auto id=QString::number(image.cacheKey());
                if(msg["frame"].toString()!=id){
                    QBuffer buffer(&jpeg);
                    buffer.open(QIODevice::WriteOnly);
                    image.save(&buffer,"JPEG",82);
                }
                return {{"state","live"},{"frame",id}};
            }
            if(op=="touch"){
                px=qBound(0.,msg["x"].toDouble(),1.);
                py=qBound(0.,msg["y"].toDouble(),1.);
                bool press=msg["press"].toBool();
                screen->pointer(px,py,press);
                if(press)releaseTouch.start(3500);else releaseTouch.stop();
            }
            if(op=="key"){
                auto k=msg["key"].toString();
                static const QStringList keys={"GoBack","GoHome","AppSwitch","Enter","Backspace","Delete","ArrowUp","ArrowDown","ArrowLeft","ArrowRight","Tab"};
                if(keys.contains(k) || (k.size()==1 && k[0].isPrint()))screen->key(k.toUtf8());
            }
            if(op=="play" || op=="settings"){
                if(!then){pending=op=="play"?"com.android.vending":"com.android.settings";deliver();}
            }
        }
        QString mode=stopping?"stopping":live?"live":online||boot.isValid()||!serial.isEmpty()||then?"boot":!devices->count()?"missing":autoPending?"boot":"off";
        return {{"state",mode}};
    }
public:
    bool serve() {
        first=false;
        autoPending=false;
        idle.setSingleShot(true);
        idle.setTimerType(Qt::PreciseTimer);
        connect(&idle,&QTimer::timeout,this,[this]{
            // The idle deadline has expired. If this browser's emulator is
            // still starting or ADB is busy, retry instead of losing it.
            if(!owned || stopping) return;
            if(!serial.isEmpty() && !then && !installing && stopCheck==StopCheck::None){
                if(online){
                    requested=false;
                    stopDevice(serial);
                }else if(!boot.isValid()){
                    // The startup grace period has expired without a ready UI.
                    // Confirm the same AVD and serial in a new scan before stopping.
                    scanDevice(true);
                }
            }
            // Ownership is cleared on successful stop or device replacement.
            // A new frame/start request restores the full idle timeout.
            idle.start(webIdleRetry);
        });
        releaseTouch.setSingleShot(true);
        connect(&releaseTouch,&QTimer::timeout,this,[this]{screen->pointer(px,py,false);});
        QImage art(480,854,QImage::Format_RGB32);
        QPainter p(&art);p.setRenderHint(QPainter::Antialiasing);paintEclipse(p);p.end();
        QBuffer buf(&server.art);buf.open(QIODevice::WriteOnly);art.save(&buf,"JPEG",94);
        server.action=[this](QJsonObject msg,QByteArray &frame){return webAction(msg,frame);};
        return server.open();
    }
    bool readyForTest() const {
        return online && screen->live() && apps.contains("com.android.vending")
            && QSettings().value("eclipse/"+devices->currentText()).toBool();
    }
    androliz() {
        setWindowTitle("androliz");
        setObjectName("main");
        setWindowIcon(Style::icon("brand"));
        resize(950,720);
        setMinimumSize(520,360);
        setAcceptDrops(true);
        QPalette dark;
        dark.setColor(QPalette::Window,QColor("#090909"));
        dark.setColor(QPalette::Base,Qt::black);
        dark.setColor(QPalette::Button,QColor("#181818"));
        dark.setColor(QPalette::WindowText,Qt::white);
        dark.setColor(QPalette::ButtonText,Qt::white);
        dark.setColor(QPalette::Text,Qt::white);
        dark.setColor(QPalette::PlaceholderText,QColor("#909090"));
        dark.setColor(QPalette::Highlight,QColor("#454545"));
        dark.setColor(QPalette::HighlightedText,Qt::white);
        dark.setColor(QPalette::Link,QColor("#dddddd"));
        qApp->setPalette(dark);
        setStyleSheet(Style::sheet());
        auto layout=new QHBoxLayout(this);
        layout->setContentsMargins(0,0,0,0);layout->setSpacing(0);
        auto button=[this](QString title, auto fn) {
            auto b=new QPushButton(title);
            b->setCursor(Qt::PointingHandCursor);
            connect(b,&QPushButton::clicked,this,fn);
            return b;
        };
        auto row=[](QBoxLayout *v, QList<QWidget*> items){
            auto h=new QHBoxLayout;
            h->setSpacing(8);
            for(auto w:items) {if(w) h->addWidget(w);else h->addStretch();}
            v->addLayout(h);
        };
        auto tiny=[&](QString icon,QString tip,auto fn) {
            auto b=button("",fn); b->setObjectName("flat");
            b->setFixedSize(32,32); b->setIcon(Style::icon(icon));
            b->setIconSize(QSize(20,20)); b->setToolTip(tip); b->setAccessibleName(tip);
            return b;
        };
        layout->addWidget(side);
        side->setObjectName("left");side->setFixedWidth(258);
        auto column=new QVBoxLayout(side);column->setContentsMargins(16,16,16,14);column->setSpacing(10);
        auto title=new QLabel("androliz"); title->setObjectName("brand");
        auto logo=new QLabel;logo->setPixmap(Style::icon("brand").pixmap(32,32));
        row(column,{logo,title,nullptr,tiny("settings","Параметры",[this]{options->show();options->raise();})});
        column->addSpacing(6);
        auto rule=[](){
            auto line=new QFrame;line->setFixedHeight(1);line->setObjectName("rule");return line;
        };
        launch->setObjectName("go");launch->setCursor(Qt::PointingHandCursor);
        column->addWidget(launch);
        auto shortcuts=new QHBoxLayout;
        shortcuts->setSpacing(7);
        for(auto b:{market,install}){
            b->setObjectName("sub");b->setIconSize(QSize(16,16));b->setCursor(Qt::PointingHandCursor);
            shortcuts->addWidget(b,1);
        }
        column->addLayout(shortcuts);
        column->addSpacing(3);
        column->addWidget(rule());
        market->setIcon(Style::icon("market"));
        market->setText(" Google Play");
        install->setIcon(Style::icon("apk"));install->setText(" APK");install->setToolTip("Установить APK");
        connect(market,&QPushButton::clicked,this,[this]{
            if(!apps.contains("com.android.vending") && !Setup::play(devices->currentText())){
                int index=devices->findText("androliz_play_35");
                if(!serial.isEmpty()){
                    QMessageBox::information(this,"Google Play","Сначала остановите текущее устройство. Google Play использует отдельный профиль Android.");
                    return;
                }
                if(index<0){setup();return;}
                devices->setCurrentIndex(index);scanDevice();
                launchPlay=true;
                status->setText("Подключаем Google Play…");return;
            }
            pending="com.android.vending";
            if(online)deliver();else start();
            screen->setFocus();
        });
        auto heading=new QLabel("ПРИЛОЖЕНИЯ");heading->setObjectName("heading");
        row(column,{heading,nullptr,tiny("refresh","Обновить список",[this]{if(online)readApps();else scanDevice();})});
        search->setPlaceholderText("Поиск приложений");search->setClearButtonEnabled(true);
        search->addAction(Style::icon("search"),QLineEdit::LeadingPosition);
        column->addWidget(search);
        grid->setViewMode(QListView::ListMode);grid->setMovement(QListView::Static);
        grid->setIconSize(QSize(32,32));grid->setSpacing(1);
        grid->setCursor(Qt::PointingHandCursor);grid->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        grid->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
        grid->setAcceptDrops(false);grid->viewport()->setAcceptDrops(false);
        grid->setContextMenuPolicy(Qt::CustomContextMenu);
        empty->setAlignment(Qt::AlignCenter);empty->setWordWrap(true);empty->setObjectName("hint");
        column->addWidget(empty,1);column->addWidget(grid,1);column->addWidget(rule());column->addWidget(all);
        auto right=new QVBoxLayout;right->setSpacing(0);layout->addLayout(right,1);
        auto bar=new QWidget;bar->setObjectName("toolbar");
        auto top=new QHBoxLayout(bar);top->setContentsMargins(14,8,14,8);
        devices->setObjectName("device");
        devices->setPlaceholderText("Android");devices->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        devices->setMinimumContentsLength(8);devices->setMinimumWidth(174);devices->setMaximumWidth(190);
        top->setSpacing(8);top->addWidget(devices,1);top->addWidget(state);top->addStretch(1);
        top->addWidget(tiny("shot","Сохранить экран Android",[this]{
            if(!screen->live()){status->setText("Сначала запустите Android");return;}
            auto path=QFileDialog::getSaveFileName(this,"Снимок экрана",QDir::homePath()+"/androliz.png","PNG (*.png)");
            if(!path.isEmpty())status->setText(screen->saveFrame(path)?"Снимок сохранён":"Ошибка сохранения");
        }));
        auto toggle=[this]{
            if(isFullScreen()){side->show();showNormal();}else{side->hide();showFullScreen();}
        };
        top->addWidget(tiny("full","Во весь экран · F11",toggle));
        connect(new QShortcut(QKeySequence(Qt::Key_F11),this),&QShortcut::activated,this,toggle);
        right->addWidget(bar);
        auto stage=new Style::Stage;
        auto canvas=new QVBoxLayout(stage);canvas->setContentsMargins(6,5,6,9);canvas->setSpacing(2);
        canvas->addWidget(screen,1);
        screen->wake=[this]{if(devices->count() && QFileInfo::exists(adb()))start();else setup();};
        keys->setObjectName("nav");
        auto tools=new QHBoxLayout(keys);tools->setSpacing(15);tools->setContentsMargins(14,4,14,4);
        auto key=[&](QString icon,QString name,QByteArray code,QString fallback){
            tools->addWidget(tiny(icon,name,[this,code,fallback]{
                if(screen->live())screen->key(code);
                else run(adb(),{"-s",serial,"shell","input","keyevent",fallback});
                screen->setFocus();
            }));
        };
        key("back","Назад","GoBack","4");key("home","Домой","GoHome","3");key("recent","Недавние","AppSwitch","187");
        canvas->addWidget(keys,0,Qt::AlignHCenter);
        right->addWidget(stage,1);
        status->setObjectName("hint");status->setAlignment(Qt::AlignCenter);
        status->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);status->setFixedHeight(27);
        right->addWidget(status);
        options->setWindowTitle("Параметры · androliz"); options->resize(710,490);
        auto settings=new QVBoxLayout(options);
        settings->setContentsMargins(18,18,18,18);
        settings->setSpacing(12);
        auto label=new QLabel("Параметры");label->setObjectName("brand");settings->addWidget(label);
        settings->addWidget(panel);
        auto form=new QVBoxLayout(panel);form->setContentsMargins(0,0,0,0);form->setSpacing(12);
        sdk->setReadOnly(true);
        row(form,{new QLabel("Android SDK"),sdk,button("Выбрать…",[this]{
            if(boot.isValid() || !serial.isEmpty()){note("Сначала остановите Android.");return;}
            auto dir=QFileDialog::getExistingDirectory(this,"Android SDK",root());
            if(!dir.isEmpty()){ sdk->setText(dir); QSettings().setValue("sdk",dir); refresh(); }
        })});
        row(form,{button("Установить Google Play",[this]{setup();}),
            button("Ускорение CPU",[this]{run(emulator(),{"-accel-check"});}),
            button("Обновить устройства",[this]{if(!boot.isValid() && serial.isEmpty())refresh();else note("Сначала остановите Android.");})});
        ram->setRange(1024,8192); ram->setSingleStep(128);
        ram->setValue(QSettings().value("ram",1280).toInt()); ram->setSuffix(" МБ");
        gpu->setObjectName("device");
        gpu->addItems({"auto","host","software"});
        gpu->setCurrentText(QSettings().value("gpu","auto").toString());
        storage->setObjectName("device");
        cores->setRange(1,qBound(1,QThread::idealThreadCount(),32));
        cores->setValue(QSettings().value("cores",2).toInt());
        for(int gb:{6,8,12,16,24,32,64,128}) storage->addItem(QString::number(gb)+" ГБ",gb);
        row(form,{new QLabel("Ядра CPU"),cores,new QLabel("ОЗУ"),ram,new QLabel("Хранилище"),storage,useDisk});
        row(form,{new QLabel("Графика"),gpu,cold,nullptr});
        auto help=new QLabel("Ядра и ОЗУ изменятся при следующем запуске Android. Для смены диска остановите Android. Каждый объём открывает отдельный профиль со своими приложениями и данными.");
        help->setWordWrap(true);form->addWidget(help);
        connect(cores,&QSpinBox::valueChanged,this,[](int n){QSettings().setValue("cores",n);});
        connect(useDisk,&QPushButton::clicked,this,[this]{
            int gb=storage->currentData().toInt();
            auto error=Setup::createDevice(gb);
            if(!error.isEmpty()){QMessageBox::warning(this,"Хранилище",error);return;}
            QSettings().setValue("device",Setup::deviceName(gb));
            autoPending=true;
            options->close();
            refresh();
        });
        connect(&wallpaper,&QFutureWatcher<bool>::finished,this,[this]{
            if(wallpaper.result()) {
                QSettings().setValue("eclipse/"+wallpaperDevice,true);
                note("Обои установлены · "+wallpaperDevice);
            } else note("Не удалось установить обои. Повторим при следующем запуске.");
        });
        night->setChecked(QSettings().value("darkAndroid",true).toBool());
        form->addWidget(night);
        connect(night,&QCheckBox::toggled,this,[this](bool on){
            QSettings().setValue("darkAndroid",on);
            applyTheme();
        });
        form->addWidget(new QLabel("Быстрый запуск сохраняет состояние при остановке. Холодный старт пропускает снимок."));
        auto journal=new QLabel("ЖУРНАЛ"); journal->setObjectName("heading");settings->addWidget(journal);
        log->setReadOnly(true); log->setMaximumBlockCount(500); settings->addWidget(log,1);
        row(settings,{button("Прервать команду",[this]{cancelled=true;if(then)proc.kill();}),
            button("Очистить журнал",[this]{log->clear();}),nullptr,button("Готово",[this]{options->close();})});
        connect(ram,&QSpinBox::valueChanged,this,[](int n){QSettings().setValue("ram",n);});
        connect(gpu,&QComboBox::currentTextChanged,this,[](QString v){QSettings().setValue("gpu",v);});
        connect(search,&QLineEdit::textChanged,this,[this]{showApps();});
        connect(all,&QCheckBox::toggled,this,[this]{showApps();});
        connect(grid,&QListWidget::customContextMenuRequested,this,[this](QPoint pos){
            auto item=grid->itemAt(pos); if(!item) return;
            QString name=item->data(Qt::UserRole).toString();
            bool ok=false;
            auto title=QInputDialog::getText(this,"Название в библиотеке",name,QLineEdit::Normal,item->text(),&ok);
            if(ok) { QSettings().setValue("alias/"+name,title.trimmed().left(40)); showApps(); }
        });
        connect(grid,&QListWidget::itemClicked,this,[this](QListWidgetItem *item){
            screen->setFocus();
            pending=item->data(Qt::UserRole).toString();
            if(online) deliver(); else start();
        });
        connect(devices,&QComboBox::currentTextChanged,this,[this](QString name){
            if(!name.isEmpty()){
                QSettings().setValue("device",name);
                int gb=name.endsWith('G') ? name.section('_',-1).chopped(1).toInt() : 6;
                storage->setCurrentIndex(storage->findData(gb?gb:6));
            }
            serial.clear(); online=false; launchPlay=false; pending.clear(); apk.clear();
            apps=name.isEmpty()?QStringList():QSettings().value(cacheKey()).toStringList();
            showApps(); controls(); scanDevice();
        });
        connect(devices,&QComboBox::activated,this,[this]{autoPending=true;controls();scanDevice();});
        connect(&clock,&QTimer::timeout,this,[this]{
            // A live authenticated stream already identifies the running AVD.
            if(online && (screen->live() || screen->starting()))return;
            if(isMinimized() && !boot.isValid())return;
            scanDevice();
            if(online && !screen->live() && !screen->starting() && !then && !isMinimized())
                status->setText("Нет изображения. Остановите устройство и запустите его через androliz.");
        });
        connect(&scan,&QFutureWatcher<Library::Result>::finished,this,[this]{
            auto r=scan.result();
            const auto idleProbe=std::exchange(idleProbeSerial,QString());
            if(stopCheck==StopCheck::Pending){
                // Discard a scan begun before the timed-out stop.
                scanDevice();
                return;
            }
            if(stopCheck==StopCheck::Scanning){
                stopCheck=StopCheck::None;
                if(r.name==devices->currentText() && r.serial.isEmpty()){
                    if(r.listed && !r.connected.contains(serial)){
                        completeStop();
                    }else{
                        // ADB may be unavailable or the guest may be offline.
                        // Neither proves that the previous stop succeeded.
                        stopCheck=StopCheck::Pending;
                        QTimer::singleShot(webIdleRetry,this,[this]{if(stopCheck==StopCheck::Pending)scanDevice();});
                    }
                    return;
                }
            }
            if(stopping || r.name!=devices->currentText() || then || installing) return;
            bool changed=serial!=r.serial || online!=r.ready;
            if(!serial.isEmpty() && r.serial!=serial) owned=false;
            serial=r.serial; online=r.ready;
            if(online && boot.isValid()){
                if(!bootConfig.isEmpty()) QSettings().setValue("quickBoot/"+r.name,bootConfig);
                note(QString("Android готов за %1 с").arg(boot.elapsed()/1000.,0,'f',1));
                boot.invalidate();
            }
            if(autoPending){
                autoPending=false;
                if(serial.isEmpty() && !boot.isValid()){start();controls();return;}
            }
            if(boot.isValid() && boot.elapsed()>bootDeadline) {
                boot.invalidate(); apk.clear();pending.clear();
                status->setText("Проверьте журнал запуска в параметрах");
            }
            if(!boot.isValid())clock.setInterval(online?4000:15000);
            // No frame/start arrived during this probe, startup has expired,
            // and detection still reports the previously known owned serial.
            if(owned && !online && !boot.isValid() && !idleProbe.isEmpty() &&
               r.listed && r.serial==idleProbe && r.connected.contains(idleProbe)){
                requested=false;
                stopDevice(r.serial);
                return;
            }
            controls();
            if(launchPlay && r.name=="androliz_play_35"){
                launchPlay=false;
                pending="com.android.vending";
                if(serial.isEmpty()){start();return;}
                if(online){deliver();return;}
            }
            if(online && changed) {
                screen->setFocus();
                status->setText("Android готов");
                const auto session=++generation;
                if(!pending.isEmpty() || !apk.isEmpty()) deliver();
                // Do not compete with the launcher for CPU during first draw.
                QTimer::singleShot(2000,this,[this,session]{
                    if(online && generation==session) applyTheme();
                });
                QTimer::singleShot(7000,this,[this,session]{
                    if(online && generation==session) applyWallpaper();
                });
                if(apps.isEmpty()) readApps();
                else QTimer::singleShot(14000,this,[this,session]{
                    if(online && generation==session) readApps();
                });
            }
        });
        if (!qApp->arguments().contains("--smoke-test")) clock.start(4000);
        connect(launch,&QPushButton::clicked,this,[this]{
            if(devices->currentIndex()<0||!QFileInfo::exists(adb())) {setup();return;}
            if(serial.isEmpty()){start();return;}
            QString id=serial;
            if(QMessageBox::question(this,"androliz","Остановить "+devices->currentText()+"?") == QMessageBox::Yes && id==serial)
                stopDevice(id);
        });
        connect(install,&QPushButton::clicked,this,[this]{
            addApk(QFileDialog::getOpenFileName(this,"Установить APK",{},"Android (*.apk)"));
        });
        connect(&installer,&QFutureWatcher<QString>::finished,this,[this]{
            installing=false; controls();
            auto error=installer.result();
            if(!error.isEmpty()){ status->setText("Ошибка установки · см. параметры");note(error);options->show();return; }
            autoPending=true;QSettings().setValue("device","androliz_play_35");
            note("Android установлен.");refresh();
        });
        stopWatchdog.setSingleShot(true);
        connect(&stopWatchdog,&QTimer::timeout,this,[this]{
            if(then && proc.state()!=QProcess::NotRunning){
                stopTimedOut=true;
                note("ADB не ответил на команду остановки · проверяем устройство");
                proc.kill();
            }
        });
        connect(&proc,&QProcess::readyReadStandardOutput,this,[this]{read();});
        connect(&proc,&QProcess::readyReadStandardError,this,[this]{read();});
        connect(&proc,&QProcess::finished,this,[this](int code,QProcess::ExitStatus state){
            finish(code == 0 && state == QProcess::NormalExit);
        });
        connect(&proc,&QProcess::errorOccurred,this,[this](QProcess::ProcessError error){
            note(proc.errorString());
            if (error == QProcess::FailedToStart) finish(false);
        });
        if(webMode || qApp->arguments().contains("--smoke-test")) { controls(); showApps(); } else refresh();
    }
    ~androliz() override {
        cancelled=true;
        if(listing){listing->disconnect(this);listing->kill();listing->waitForFinished(1000);}
        installer.waitForFinished();
        wallpaper.waitForFinished();
        scan.waitForFinished();
        proc.disconnect(this);
        if (proc.state()!=QProcess::NotRunning) {proc.kill();proc.waitForFinished(2000);}
    }
};
int main(int argc,char **argv) {
    for(int i=1;i<argc;++i)if(QByteArray(argv[i])=="--web")qputenv("QT_QPA_PLATFORM","offscreen");
    QApplication app(argc,argv);
    app.setStyle("Fusion");
    app.setOrganizationName("androliz");
    app.setApplicationName("androliz");
    if (app.arguments().contains("--install-sdk") && app.arguments().contains("--accept-android-sdk-license")) {
        std::atomic_bool stop{false};
        const auto root=defaultSdk();
        auto error=Setup::install(root,stop,[](QString text){ QTextStream(stdout)<<text<<Qt::endl; });
        if(!error.isEmpty()) {
            QTextStream(stderr)<<error<<Qt::endl;
            return 1;
        }
        if(app.arguments().contains("--check-acceleration")) {
            const auto emulator=binary(root+"/emulator/emulator");
            const int code=QProcess::execute(emulator,{"-accel-check"});
            if(code<0) {
                QTextStream(stderr)<<"Не удалось выполнить проверку ускорения: "<<emulator<<Qt::endl;
                return 1;
            }
            return code;
        }
        return 0;
    }
    androliz window;
    if(app.arguments().contains("--web")){
        if(!window.serve()){qWarning("Check port 8787, HTTPS origin and key file");return 1;}
        QTextStream(stdout)<<"http://127.0.0.1:8787/"<<Qt::endl;
        return app.exec();
    }
    window.show();
    if (app.arguments().contains("--smoke-test")) QTimer::singleShot(500,&app,&QCoreApplication::quit);
    QTimer poll;
    if(app.arguments().contains("--integration-test")) {
        QObject::connect(&poll,&QTimer::timeout,&app,[&]{
            if(window.readyForTest()) app.quit();
        });
        poll.start(1000);
        QTimer::singleShot(300000,&app,[&]{app.exit(2);});
    }
    return app.exec();
}
