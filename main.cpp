#include <QtWidgets>
#include "setup.h"
#include "library.h"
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
    QComboBox *devices = new QComboBox, *gpu = new QComboBox;
    QSpinBox *ram = new QSpinBox;
    QCheckBox *cold = new QCheckBox("Холодный старт");
    QPlainTextEdit *log = new QPlainTextEdit;
    QLabel *status = new QLabel;
    QPushButton *launch = new QPushButton("▶   Запустить Android");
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
    QDialog *options = new QDialog(this);
    QListWidget *grid = new QListWidget;
    QLineEdit *search = new QLineEdit;
    QCheckBox *all = new QCheckBox("Все приложения");
    QLabel *state = new QLabel, *empty = new QLabel;
    QWidget *keys = new QWidget;
    QFutureWatcher<Library::Result> scan;
    QString serial, pending, apk;
    QStringList apps;
    QTimer clock;
    QElapsedTimer boot;
    bool online=false;
    QString cacheKey() const { return "apps/"+devices->currentText(); }
    void controls() {
        bool busy=bool(then)||installing;
        bool active=!serial.isEmpty()||boot.isValid();
        bool available=devices->currentIndex()>=0 && QFileInfo::exists(adb());
        panel->setEnabled(!busy && !boot.isValid());
        launch->setText(!available?"Установить Android":active?"Остановить":"Запустить Android");
        launch->setEnabled(!busy && (!active||!serial.isEmpty()));
        devices->setEnabled(!busy && !boot.isValid());
        install->setEnabled(!busy && available && !boot.isValid() && (!active||online));
        keys->setEnabled(!busy && online);
        grid->setEnabled(!busy && (!active||online));
        state->setText(installing?"Установка":online?"●  В сети":active?"Загрузка Android…":"Выключен");
        state->setStyleSheet(online?"color:#62dfb9":"color:#acb7ce");
    }
    void showApps() {
        grid->clear();
        const QStringList main={"com.android.chrome","com.android.settings","com.android.camera2",
            "com.google.android.documentsui","com.google.android.deskclock"};
        auto custom=QSettings().value(cacheKey()+"/installed").toStringList();
        QStringList shown;
        for(auto package:apps) {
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
            item->setTextAlignment(Qt::AlignHCenter);
        }
        empty->setText(!apps.isEmpty()?"По вашему запросу ничего не найдено":
            online?"Читаем список приложений…":"Запустите Android или перетащите сюда APK");
        empty->setVisible(grid->count()==0);
        grid->setVisible(grid->count()!=0);
    }
    void scanDevice() {
        if(scan.isRunning()||then||installing||devices->currentText().isEmpty()||!QFileInfo::exists(adb())) return;
        scan.setFuture(QtConcurrent::run(Library::detect,adb(),devices->currentText()));
    }
    void readApps() {
        if(!online||then||installing) return;
        run(adb(),{"-s",serial,"shell","pm","list","packages","-3"},[this](QString list){
            QStringList custom;
            for(auto line:list.split('\n')) if(line.startsWith("package:")) custom<<line.mid(8).trimmed();
            QSettings().setValue(cacheKey()+"/installed",custom);
            run(adb(),{"-s",serial,"shell","cmd","package","query-activities","--brief","--components",
                "-a","android.intent.action.MAIN","-c","android.intent.category.LAUNCHER"},[this](QString result){
                QStringList found;
                for(auto line:result.split('\n')) {
                    auto name=line.section('/',0,0).trimmed();
                    if(line.contains('/') && name.contains(QRegularExpression("^[a-zA-Z0-9_]+([.][a-zA-Z0-9_]+)+$"))
                       && !found.contains(name)) found<<name;
                }
                if(found.isEmpty()) { status->setText("Список приложений недоступен"); return; }
                apps=found;
                QSettings().setValue(cacheKey(),apps);
                showApps();
                status->setText("Перетащите APK в окно для установки");
            });
        });
    }
    void deliver() {
        if(!online || then || installing) return;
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
    void resizeEvent(QResizeEvent *event) override {
        QWidget::resizeEvent(event);
        bool compact=height()<480 || width()<720;
        int pad=compact?10:22;
        layout()->setContentsMargins(pad,pad,pad,pad);
        layout()->setSpacing(compact?6:16);
        grid->setGridSize(compact?QSize(108,96):QSize(124,118));
        grid->setIconSize(compact?QSize(46,46):QSize(64,64));
        search->setPlaceholderText(compact?"Поиск":"Найти приложение");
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
        read();
        auto callback = std::exchange(then, {});
        controls();
        status->setText(ok ? "Готово" : "Ошибка");
        if (ok) callback(output);
        else note("Команда не выполнена. Проверьте журнал и путь к SDK.");
    }
    void run(QString file, QStringList args, std::function<void(QString)> callback = [](QString){}) {
        if (then || installing) return;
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
        proc.start(file, args);
        proc.closeWriteChannel();
    }
    void refresh() {
        devices->clear();
        showApps();
        controls();
        if (!QFileInfo::exists(emulator())) {
            status->setText("Нужен Android SDK");
            note("Установите Android или выберите существующий SDK.");
            firstLaunch();
            return;
        }
        run(emulator(), {"-list-avds"}, [this](QString list){
            for (auto line : list.split('\n')) {
                line = line.trimmed();
                if (line.contains(QRegularExpression("^[A-Za-z0-9._-]+$"))) devices->addItem(line);
            }
            if (devices->count()) {
                int index=devices->findText("androliz_35");
                devices->setCurrentIndex(qMax(0,index));
            }
            controls();
            firstLaunch();
            scanDevice();
        });
    }
    void setup() {
        if (then || installing) return;
        QMessageBox box(QMessageBox::Question, "Установка Android 15",
            "androliz скачает с серверов Google недостающие компоненты Android Emulator, "
            "ADB и образ Android 15 (до 2,3 ГБ) и создаст устройство androliz_35.<br><br>"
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
        if (boot.isValid() || devices->currentIndex()<0 || installing || then) return;
        QStringList args{"-avd",devices->currentText(),"-memory",QString::number(ram->value()),
                         "-gpu",gpu->currentText()};
        if (ram->value()<2560) {
            args << "-lowram" << "-no-snapshot" << "-no-boot-anim" << "-feature" << "-Vulkan";
            note("Экономия памяти · снимки состояния и Vulkan отключены.");
        } else if (cold->isChecked()) args << "-no-snapshot-load";
        QProcess vm;
        vm.setProgram(emulator());
        vm.setArguments(args);
        vm.setProcessEnvironment(environment());
        auto dir = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
        QDir().mkpath(dir);
        auto path = dir+"/emulator.log";
        vm.setStandardOutputFile(path,QIODevice::Append);
        vm.setProcessChannelMode(QProcess::MergedChannels);
        if (vm.startDetached()) {
            boot.start(); controls();
            note("Запуск "+devices->currentText()+" · "+path);
            status->setText("Ожидаем загрузки Android…");
        } else {pending.clear(); apk.clear(); status->setText(vm.errorString());}
    }
public:
    androliz() {
        setWindowTitle("androliz");
        setWindowIcon(QIcon(Library::icon("brand","a")));
        resize(820,570);
        setMinimumSize(590,350);
        setAcceptDrops(true);
        setStyleSheet(R"(
            QWidget {background:#10141e;color:#edf2fc;font-size:14px}
            QLabel#brand {font-size:25px;font-weight:700;letter-spacing:1px}
            QLabel#heading {font-size:20px;font-weight:600}
            QLabel#hint {color:#97a6be;font-size:13px}
            QPushButton,QLineEdit,QComboBox,QSpinBox,QPlainTextEdit {
                background:#202939;border:1px solid #334056;border-radius:9px;padding:10px 13px}
            QPushButton:hover {background:#2b3a53}
            QPushButton#go {background:#72e6bb;color:#10271f;font-weight:700;padding:11px 18px}
            QPushButton#go:hover {background:#98ffdc}
            QPushButton:disabled,QPushButton#go:disabled {background:#191f2c;color:#78869b}
            QListWidget {border:none;outline:none}
            QListWidget::item {border-radius:14px;padding:4px}
            QListWidget::item:hover,QListWidget::item:selected {background:#242e42}
            QPlainTextEdit {background:#0b1019;color:#b6cadd;font-family:monospace;font-size:13px}
        )");
        auto layout = new QVBoxLayout(this);
        layout->setContentsMargins(26,22,26,18);
        layout->setSpacing(18);
        auto button=[this](QString title, auto fn) {
            auto b=new QPushButton(title);
            connect(b,&QPushButton::clicked,this,fn);
            return b;
        };
        auto row=[](QBoxLayout *v, QList<QWidget*> items){
            auto h=new QHBoxLayout;
            h->setSpacing(10);
            for(auto w:items) {if(w) h->addWidget(w);else h->addStretch();}
            v->addLayout(h);
        };
        auto title=new QLabel("androliz"); title->setObjectName("brand");
        auto logo=new QLabel; logo->setPixmap(Library::icon("brand","a").scaled(36,36,Qt::KeepAspectRatio,Qt::SmoothTransformation));
        row(layout,{logo,title,nullptr,state,button("Параметры",[this]{ options->show(); options->raise(); })});
        launch->setObjectName("go");
        devices->setMinimumWidth(175);
        devices->setPlaceholderText("Нет устройств");
        row(layout,{devices,launch,nullptr,install});
        auto heading=new QLabel("Приложения"); heading->setObjectName("heading");
        search->setPlaceholderText("Найти приложение");
        search->setClearButtonEnabled(true);
        search->setMaximumWidth(228);
        row(layout,{heading,nullptr,all,search,button("Обновить",[this]{if(online) readApps(); else scanDevice();})});
        grid->setViewMode(QListView::IconMode);
        grid->setResizeMode(QListView::Adjust);
        grid->setMovement(QListView::Static);
        grid->setGridSize(QSize(124,118));
        grid->setIconSize(QSize(64,64));
        grid->setCursor(Qt::PointingHandCursor);
        grid->setAcceptDrops(false);
        grid->viewport()->setAcceptDrops(false);
        grid->setContextMenuPolicy(Qt::CustomContextMenu);
        empty->setAlignment(Qt::AlignCenter);
        empty->setObjectName("hint");
        layout->addWidget(empty,1);
        layout->addWidget(grid,1);
        auto tools=new QHBoxLayout(keys);
        tools->setContentsMargins(0,0,0,0);
        auto key=[&](QString name,QString code){
            tools->addWidget(button(name,[this,code]{run(adb(),{"-s",serial,"shell","input","keyevent",code});}));
        };
        key("Назад","4"); key("Домой","3"); key("Недавние","187");
        status->setObjectName("hint");
        status->setWordWrap(true);
        row(layout,{status,nullptr,keys});
        options->setWindowTitle("Параметры · androliz"); options->resize(710,490);
        auto settings=new QVBoxLayout(options);
        settings->addWidget(panel);
        auto form=new QVBoxLayout(panel);
        sdk->setReadOnly(true);
        row(form,{new QLabel("Android SDK"),sdk,button("Выбрать…",[this]{
            auto dir=QFileDialog::getExistingDirectory(this,"Android SDK",root());
            if(!dir.isEmpty()){ sdk->setText(dir); QSettings().setValue("sdk",dir); refresh(); }
        })});
        row(form,{button("Установить Android 15",[this]{setup();}),
            button("Ускорение CPU",[this]{run(emulator(),{"-accel-check"});}),
            button("Обновить устройства",[this]{refresh();})});
        ram->setRange(1280,8192); ram->setSingleStep(256);
        ram->setValue(QSettings().value("ram",1280).toInt()); ram->setSuffix(" МБ");
        gpu->addItems({"auto","host","software"});
        gpu->setCurrentText(QSettings().value("gpu","auto").toString());
        row(form,{new QLabel("Память"),ram,new QLabel("Графика"),gpu,cold});
        form->addWidget(new QLabel("Ниже 2560 МБ отключены Vulkan и снимки состояния. Изменения применятся при запуске."));
        log->setReadOnly(true); log->setMaximumBlockCount(2000); settings->addWidget(log,1);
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
            pending=item->data(Qt::UserRole).toString();
            if(online) deliver(); else start();
        });
        connect(devices,&QComboBox::currentTextChanged,this,[this](QString name){
            serial.clear(); online=false; pending.clear(); apk.clear();
            apps=name.isEmpty()?QStringList():QSettings().value(cacheKey()).toStringList();
            showApps(); controls(); scanDevice();
        });
        connect(&clock,&QTimer::timeout,this,[this]{scanDevice();});
        connect(&scan,&QFutureWatcher<Library::Result>::finished,this,[this]{
            auto r=scan.result();
            if(r.name!=devices->currentText() || then || installing) return;
            bool changed=serial!=r.serial || online!=r.ready;
            serial=r.serial; online=r.ready;
            if(online) boot.invalidate();
            if(boot.isValid() && boot.elapsed()>240000) {
                boot.invalidate(); apk.clear();pending.clear();
                status->setText("Проверьте журнал запуска в параметрах");
            }
            controls();
            if(online && changed) {
                if(!pending.isEmpty() || !apk.isEmpty()) {
                    deliver();
                    QTimer::singleShot(5500,this,[this]{if(online&&!then)readApps();});
                } else readApps();
            }
        });
        if (!qApp->arguments().contains("--smoke-test")) clock.start(4000);
        connect(launch,&QPushButton::clicked,this,[this]{
            if(devices->currentIndex()<0||!QFileInfo::exists(adb())) {setup();return;}
            if(serial.isEmpty()){start();return;}
            QString id=serial;
            if(QMessageBox::question(this,"androliz","Остановить "+devices->currentText()+"?") == QMessageBox::Yes && id==serial)
                run(adb(),{"-s",id,"emu","kill"},[this](QString){
                    pending.clear(); apk.clear(); online=false; serial.clear(); boot.invalidate(); controls();
                });
        });
        connect(install,&QPushButton::clicked,this,[this]{
            addApk(QFileDialog::getOpenFileName(this,"Установить APK",{},"Android (*.apk)"));
        });
        connect(&installer,&QFutureWatcher<QString>::finished,this,[this]{
            installing=false; controls();
            auto error=installer.result();
            if(!error.isEmpty()){ status->setText("Ошибка установки · см. параметры");note(error);options->show();return; }
            note("Android установлен.");refresh();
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
        if(qApp->arguments().contains("--smoke-test")) { controls(); showApps(); } else refresh();
    }
    ~androliz() override {
        cancelled=true;
        installer.waitForFinished();
        scan.waitForFinished();
        proc.disconnect(this);
        if (proc.state()!=QProcess::NotRunning) {proc.kill();proc.waitForFinished(2000);}
    }
};
int main(int argc,char **argv) {
    QApplication app(argc,argv);
    app.setOrganizationName("androliz");
    app.setApplicationName("androliz");
    if (app.arguments().contains("--install-sdk") && app.arguments().contains("--accept-android-sdk-license")) {
        std::atomic_bool stop{false};
        auto error=Setup::install(defaultSdk(),stop,[](QString text){ QTextStream(stdout)<<text<<Qt::endl; });
        if(!error.isEmpty()) QTextStream(stderr)<<error<<Qt::endl;
        return error.isEmpty()?0:1;
    }
    androliz window;
    window.show();
    if (app.arguments().contains("--smoke-test")) QTimer::singleShot(500,&app,&QCoreApplication::quit);
    return app.exec();
}
