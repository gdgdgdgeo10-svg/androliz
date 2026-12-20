#include <QtWidgets>
#include "setup.h"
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
    QComboBox *devices = new QComboBox, *gpu = new QComboBox, *targets = new QComboBox;
    QSpinBox *ram = new QSpinBox;
    QCheckBox *cold = new QCheckBox("Холодный старт");
    QPlainTextEdit *log = new QPlainTextEdit;
    QLabel *status = new QLabel;
    QPushButton *launch = new QPushButton("▶   Запустить Android");
    QPushButton *install = new QPushButton("Установить APK");
    QPushButton *stop = new QPushButton("Остановить");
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
    void controls() {
        launch->setEnabled(devices->currentIndex() >= 0);
        install->setEnabled(targets->currentIndex() >= 0);
        stop->setEnabled(targets->currentIndex() >= 0);
        panel->setEnabled(!then && !installing);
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
        targets->clear();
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
            if (devices->count()) devices->setCurrentIndex(0);
            if (!devices->count()) note("Нет виртуальных устройств. Нажмите «Установить Android 15».");
            controls();
            firstLaunch();
            if (!QFileInfo::exists(adb())) return;
            run(adb(), {"devices"}, [this](QString data){
                for (auto line : data.split('\n')) {
                    auto fields = line.simplified().split(' ');
                    if (fields.size() >= 2 && fields[0].contains(QRegularExpression("^emulator-[0-9]+$"))
                        && fields[1]=="device") targets->addItem(fields[0]);
                }
                if (targets->count()) targets->setCurrentIndex(0);
                controls();
            });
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
        vm.setStandardErrorFile(path,QIODevice::Append);
        if (vm.startDetached()) {
            note("Запуск " + devices->currentText() + ". После загрузки нажмите «Обновить». Журнал — " + path);
        } else note(vm.errorString());
    }
public:
    androliz() {
        setWindowTitle("androliz • Android");
        resize(780,620);
        setStyleSheet(R"(
            QWidget {background:#121721;color:#edf2fc;font-size:14px}
            QLabel#brand {font-size:30px;font-weight:700;color:#77e6c1}
            QLabel#status {color:#97b1ce}
            QPushButton,QLineEdit,QComboBox,QSpinBox,QPlainTextEdit {
                background:#202a39;border:1px solid #35445a;border-radius:7px;padding:9px}
            QPushButton:hover {background:#30415a}
            QPushButton#go {background:#79edc6;color:#10271f;font-weight:700;padding:13px}
            QPushButton:disabled,QPushButton#go:disabled {background:#1b2230;color:#8490a2}
            QPlainTextEdit {background:#0b1019;color:#b6cadd;font-family:monospace;font-size:13px}
        )");
        auto layout = new QVBoxLayout(this);
        layout->setContentsMargins(22,18,22,18);
        auto row = [](QBoxLayout *parent, QList<QWidget*> items) {
            auto h = new QHBoxLayout;
            for (auto w:items) h->addWidget(w);
            parent->addLayout(h);
        };
        auto button = [this](QString label, auto action) {
            auto b = new QPushButton(label);
            connect(b,&QPushButton::clicked,this,action);
            return b;
        };
        auto title = new QLabel("androliz");
        title->setObjectName("brand");
        status->setObjectName("status");
        status->setAlignment(Qt::AlignRight|Qt::AlignVCenter);
        row(layout,{title,status});
        layout->addWidget(panel);
        auto form = new QVBoxLayout(panel);
        form->setContentsMargins(0,8,0,6);
        form->setSpacing(10);
        row(form,{new QLabel("Android SDK"),sdk,button("Выбрать…",[this]{
            auto dir = QFileDialog::getExistingDirectory(this,"Android SDK",root());
            if (!dir.isEmpty()) { sdk->setText(dir); QSettings().setValue("sdk",dir); refresh(); }
        })});
        sdk->setReadOnly(true);
        row(form,{button("Установить Android 15",[this]{setup();}),
        button("Ускорение CPU",[this]{run(emulator(),{"-accel-check"});})});
        devices->setPlaceholderText("Выберите устройство");
        devices->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
        row(form,{new QLabel("Устройство"),devices,button("Обновить",[this]{refresh();})});
        ram->setRange(1280,8192);
        ram->setSingleStep(256);
        ram->setValue(1280);
        ram->setSuffix(" МБ");
        gpu->addItems({"auto","host","software"});
        row(form,{new QLabel("Память"),ram,new QLabel("Графика"),gpu,cold});
        launch->setObjectName("go");
        form->addWidget(launch);
        targets->setPlaceholderText("Нет подключений");
        targets->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
        row(form,{new QLabel("ADB"),targets,install,stop});
        log->setReadOnly(true);
        log->setMaximumBlockCount(4000);
        layout->addWidget(log,1);
        row(layout,{button("Прервать команду",[this]{cancelled=true; if (then) proc.kill();}),
                    button("Очистить журнал",[this]{log->clear();})});
        connect(launch,&QPushButton::clicked,this,[this]{start();});
        connect(&installer,&QFutureWatcher<QString>::finished,this,[this]{
            installing=false;
            controls();
            const auto error=installer.result();
            if(!error.isEmpty()) { status->setText("Установка прервана"); note(error); return; }
            note("Android установлен. Выберите androliz_35 и нажмите «Запустить Android».");
            refresh();
        });
        connect(install,&QPushButton::clicked,this,[this]{
            auto file = QFileDialog::getOpenFileName(this,"Установить APK",{},"Android (*.apk)");
            if (!file.isEmpty()) run(adb(),{"-s",targets->currentText(),"install","-r",file});
        });
        connect(stop,&QPushButton::clicked,this,[this]{
            auto id = targets->currentText();
            if (QMessageBox::question(this,"androliz","Остановить "+id+"?") == QMessageBox::Yes)
                run(adb(),{"-s",id,"emu","kill"},[this](QString){targets->removeItem(targets->currentIndex());if(targets->count()) targets->setCurrentIndex(0);controls();});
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
        refresh();
    }
    ~androliz() override {
        cancelled=true;
        installer.waitForFinished();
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
