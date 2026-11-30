#include "config.h"
#include "system_info.h"

#include <QApplication>
#include <QMainWindow>
#include <QWidget>
#include <QFrame>
#include <QLabel>
#include <QPushButton>
#include <QLineEdit>
#include <QComboBox>
#include <QSettings>
#include <QCloseEvent>
#include <QCheckBox>
#include <QSpinBox>
#include <QStackedWidget>
#include <QListWidget>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QProgressBar>
#include <QPropertyAnimation>
#include <QGraphicsOpacityEffect>
#include <QEasingCurve>
#include <QTimer>
#include <QProcess>
#include <QClipboard>
#include <QMessageBox>
#include <QFileInfo>
#include <QFile>
#include <QDir>
#include <QSaveFile>
#include <QStandardPaths>
#include <QDialog>
#include <QPlainTextEdit>
#include <QDateTime>
#include <QHeaderView>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QAbstractItemView>
#include <QStringList>
#include <QCoreApplication>
#include <QRegularExpression>
#include <QStyle>
#include <algorithm>
#include <memory>

namespace {
using namespace nexus;

QString bytes(quint64 n) { return QString::fromStdString(FormatBytes(n)); }

class MetricCard final : public QFrame {
public:
    QLabel *value{}, *note{};
    QProgressBar *bar{};
    QPropertyAnimation *barAnimation{};
    bool animationsEnabled = true;
    explicit MetricCard(const QString& title, QWidget *parent=nullptr) : QFrame(parent) {
        setObjectName("metricCard");
        auto *l = new QVBoxLayout(this); l->setContentsMargins(18,16,18,16); l->setSpacing(8);
        auto *t = new QLabel(title); t->setObjectName("muted");
        value = new QLabel("--"); value->setObjectName("metricValue");
        note = new QLabel("Ожидание данных"); note->setObjectName("muted");
        bar = new QProgressBar; bar->setRange(0,100); bar->setTextVisible(false); bar->setFixedHeight(7);
        barAnimation = new QPropertyAnimation(bar, "value", this);
        barAnimation->setDuration(280);
        barAnimation->setEasingCurve(QEasingCurve::OutCubic);
        l->addWidget(t); l->addWidget(value); l->addWidget(bar); l->addWidget(note);
    }
    void setMetric(double pct, const QString& val, const QString& sub) {
        value->setText(val); note->setText(sub);
        const int target = std::clamp(static_cast<int>(pct),0,100);
        if (barAnimation && animationsEnabled) {
            barAnimation->stop();
            barAnimation->setStartValue(bar->value());
            barAnimation->setEndValue(target);
            barAnimation->start();
        } else {
            if (barAnimation) barAnimation->stop();
            bar->setValue(target);
        }
    }
};

class MainWindow final : public QMainWindow {
    ConfigStore store_;
    QProcess agent_;
    QTimer refresh_;
    QStackedWidget *pages_{};
    QListWidget *nav_{};
    QLabel *agentStatus_{}, *hostLabel_{}, *osLabel_{}, *uptimeLabel_{}, *diskLabel_{}, *logLabel_{};
    MetricCard *cpu_{}, *ram_{};
    QLineEdit *token_{}, *userId_{};
    QSpinBox *countdown_{};
    QCheckBox *lifecycleNotifications_{}, *resourceAlerts_{};
    QCheckBox *animationsCheck_{};
    QCheckBox *agentAutostartCheck_{}, *guiAutostartCheck_{};
    QComboBox *themeChoice_{}, *refreshChoice_{};
    QPushButton *saveButton_{}, *agentButton_{}, *saveUiButton_{}, *saveStartupButton_{}, *journalButton_{};
    QTableWidget *processTable_{};
    bool loading_ = false;
    bool loadingUiPreferences_ = false;
    bool loadingStartupPreferences_ = false;
    bool animationsEnabled_ = true;
    bool stopRequested_ = false;
    bool closingAfterStop_ = false;
    int refreshIntervalMs_ = 1200;
    qint64 lastSystemdCheckMs_ = 0;
    bool systemdLoaded_ = false;
    bool systemdActive_ = false;
    bool systemdEnabled_ = false;

    void switchPage(int index) {
        if (!pages_ || index < 0 || index >= pages_->count() || index == pages_->currentIndex()) return;
        pages_->setCurrentIndex(index);
        QWidget *page = pages_->currentWidget();
        if (!page || !animationsEnabled_) return;

        // A short fade makes navigation feel responsive without keeping a permanent timer alive.
        auto *effect = new QGraphicsOpacityEffect(page);
        effect->setOpacity(0.78);
        page->setGraphicsEffect(effect);
        auto *animation = new QPropertyAnimation(effect, "opacity", this);
        animation->setDuration(190);
        animation->setStartValue(0.78);
        animation->setEndValue(1.0);
        animation->setEasingCurve(QEasingCurve::OutCubic);
        connect(animation, &QPropertyAnimation::finished, this, [page, effect, animation] {
            if (page && page->graphicsEffect() == effect) page->setGraphicsEffect(nullptr);
            animation->deleteLater();
        });
        animation->start();
    }

    QWidget *makeDashboard() {
        auto *w = new QWidget; auto *root = new QVBoxLayout(w); root->setContentsMargins(28,26,28,24); root->setSpacing(18);
        auto *head = new QHBoxLayout; auto *titles = new QVBoxLayout;
        auto *h = new QLabel("Обзор системы"); h->setObjectName("pageTitle");
        auto *sub = new QLabel("Состояние компьютера и агента NexusPC"); sub->setObjectName("muted"); titles->addWidget(h); titles->addWidget(sub);
        agentStatus_ = new QLabel("АГЕНТ ОСТАНОВЛЕН"); agentStatus_->setObjectName("statusPill"); head->addLayout(titles); head->addStretch(); head->addWidget(agentStatus_); root->addLayout(head);
        auto *grid = new QGridLayout; grid->setSpacing(14);
        cpu_ = new MetricCard("ПРОЦЕССОР"); ram_ = new MetricCard("ОПЕРАТИВНАЯ ПАМЯТЬ");
        grid->addWidget(cpu_,0,0); grid->addWidget(ram_,0,1); root->addLayout(grid);
        auto *info = new QFrame; info->setObjectName("panel"); auto *il = new QGridLayout(info); il->setContentsMargins(20,18,20,18); il->setHorizontalSpacing(32); il->setVerticalSpacing(12);
        hostLabel_ = new QLabel("Компьютер: --"); osLabel_ = new QLabel("ОС: --"); uptimeLabel_ = new QLabel("Аптайм: --"); diskLabel_ = new QLabel("Диск: --");
        for (auto *x : {hostLabel_,osLabel_,uptimeLabel_,diskLabel_}) x->setObjectName("infoText");
        il->addWidget(hostLabel_,0,0); il->addWidget(osLabel_,0,1); il->addWidget(uptimeLabel_,1,0); il->addWidget(diskLabel_,1,1); root->addWidget(info);
        auto *actions = new QHBoxLayout; agentButton_ = new QPushButton("Запустить Telegram-агент"); agentButton_->setObjectName("primary");
        auto *diag = new QPushButton("Обновить процессы"); connect(diag,&QPushButton::clicked,this,[this]{refreshProcesses();});
        auto *copyReport = new QPushButton("Скопировать сводку ПК");
        connect(copyReport,&QPushButton::clicked,this,[this]{copyDiagnosticSummary();});
        journalButton_ = new QPushButton("Журнал агента");
        connect(journalButton_,&QPushButton::clicked,this,[this]{showAgentJournal();});
        actions->addWidget(agentButton_); actions->addWidget(diag); actions->addWidget(copyReport); actions->addWidget(journalButton_); actions->addStretch(); root->addLayout(actions);
        logLabel_ = new QLabel("Агент использует только Telegram Bot API. Пользовательская Telegram-сессия не требуется."); logLabel_->setObjectName("muted"); logLabel_->setWordWrap(true); root->addWidget(logLabel_); root->addStretch();
        connect(agentButton_,&QPushButton::clicked,this,[this]{toggleAgent();});
        return w;
    }

    QWidget *makeTelegram() {
        auto *w = new QWidget; auto *root = new QVBoxLayout(w); root->setContentsMargins(28,26,28,24); root->setSpacing(16);
        auto *h = new QLabel("Telegram и безопасность"); h->setObjectName("pageTitle"); root->addWidget(h);
        auto *desc = new QLabel("Подключается отдельный бот, созданный через BotFather. NexusPC не входит в ваш личный Telegram и не читает его сессии."); desc->setObjectName("muted"); desc->setWordWrap(true); root->addWidget(desc);
        auto *panel = new QFrame; panel->setObjectName("panel"); auto *form = new QGridLayout(panel); form->setContentsMargins(20,20,20,20); form->setVerticalSpacing(14); form->setHorizontalSpacing(16);
        form->addWidget(new QLabel("Bot Token"),0,0); token_ = new QLineEdit; token_->setEchoMode(QLineEdit::Password); token_->setPlaceholderText("123456789:••••••••••••"); token_->setClearButtonEnabled(true); form->addWidget(token_,0,1);
        form->addWidget(new QLabel("Ваш Telegram ID"),1,0); userId_ = new QLineEdit; userId_->setPlaceholderText("Например, 123456789"); form->addWidget(userId_,1,1);
        form->addWidget(new QLabel("Таймер подтверждения"),2,0); countdown_ = new QSpinBox; countdown_->setRange(10,120); countdown_->setSuffix(" сек."); form->addWidget(countdown_,2,1);
        lifecycleNotifications_ = new QCheckBox("Уведомлять, когда ПК становится Online, и при штатном выключении"); form->addWidget(lifecycleNotifications_,3,0,1,2);
        resourceAlerts_ = new QCheckBox("Уведомлять при длительной загрузке CPU/RAM выше 90%"); form->addWidget(resourceAlerts_,4,0,1,2);
        saveButton_ = new QPushButton("Сохранить настройки"); saveButton_->setObjectName("primary"); form->addWidget(saveButton_,5,1); root->addWidget(panel);
        auto *warning = new QLabel("Хранение: config.json в ~/.config/nexus-pc-control, права доступа 0600. Сейчас токен хранится локально в открытом виде, защищённый правами Unix. Не загружайте этот файл в GitHub и не отправляйте его другим людям."); warning->setObjectName("warning"); warning->setWordWrap(true); root->addWidget(warning); root->addStretch();
        connect(saveButton_,&QPushButton::clicked,this,[this]{saveConfig();});
        return w;
    }

    QWidget *makeDiagnostics() {
        auto *w = new QWidget; auto *root = new QVBoxLayout(w); root->setContentsMargins(28,26,28,24); root->setSpacing(14);
        auto *h = new QLabel("Диагностика процессов"); h->setObjectName("pageTitle"); root->addWidget(h);
        auto *sub = new QLabel("Список формируется по данным /proc. Сводка для отправки не содержит Bot Token или Telegram ID."); sub->setObjectName("muted"); root->addWidget(sub);
        processTable_ = new QTableWidget(0,4); processTable_->setHorizontalHeaderLabels({"PID","Процесс","CPU %","RAM MiB"}); processTable_->horizontalHeader()->setSectionResizeMode(1,QHeaderView::Stretch); processTable_->setEditTriggers(QAbstractItemView::NoEditTriggers); processTable_->setSelectionBehavior(QAbstractItemView::SelectRows); processTable_->verticalHeader()->hide(); root->addWidget(processTable_);
        auto *b = new QPushButton("Обновить список"); connect(b,&QPushButton::clicked,this,[this]{refreshProcesses();}); root->addWidget(b,0,Qt::AlignLeft); return w;
    }

    QWidget *makeSettings() {
        auto *w = new QWidget; auto *root = new QVBoxLayout(w); root->setContentsMargins(28,26,28,24); root->setSpacing(16);
        auto *h = new QLabel("Настройки приложения"); h->setObjectName("pageTitle"); root->addWidget(h);
        auto *desc = new QLabel("Настройки интерфейса и автоматического запуска. Telegram Token и ID здесь не отображаются и не копируются."); desc->setObjectName("muted"); desc->setWordWrap(true); root->addWidget(desc);

        auto *panel = new QFrame; panel->setObjectName("panel"); auto *form = new QGridLayout(panel);
        form->setContentsMargins(20,20,20,20); form->setHorizontalSpacing(18); form->setVerticalSpacing(16);
        form->addWidget(new QLabel("Тема интерфейса"),0,0);
        themeChoice_ = new QComboBox; themeChoice_->addItem("Тёмная",0); themeChoice_->addItem("Светлая",1); form->addWidget(themeChoice_,0,1);
        form->addWidget(new QLabel("Обновление статистики"),1,0);
        refreshChoice_ = new QComboBox;
        refreshChoice_->addItem("1,2 секунды",1200); refreshChoice_->addItem("2 секунды",2000); refreshChoice_->addItem("5 секунд",5000);
        form->addWidget(refreshChoice_,1,1);
        animationsCheck_ = new QCheckBox("Плавные переходы и анимации показателей"); form->addWidget(animationsCheck_,2,0,1,2);
        saveUiButton_ = new QPushButton("Сохранить настройки интерфейса"); saveUiButton_->setObjectName("primary"); form->addWidget(saveUiButton_,3,1);
        auto *startupTitle = new QLabel("Автоматический запуск"); startupTitle->setObjectName("pageTitle"); form->addWidget(startupTitle,4,0,1,2);
        agentAutostartCheck_ = new QCheckBox("Запускать Telegram-агент при входе в систему (systemd)");
        agentAutostartCheck_->setToolTip("Включает пользовательскую службу systemd и запускает агента сейчас. При отключении автозапуска уже работающая служба продолжит работать до остановки или завершения сеанса.");
        form->addWidget(agentAutostartCheck_,5,0,1,2);
        guiAutostartCheck_ = new QCheckBox("Открывать окно NexusPC автоматически при входе в систему");
        form->addWidget(guiAutostartCheck_,6,0,1,2);
        saveStartupButton_ = new QPushButton("Применить настройки автозапуска"); form->addWidget(saveStartupButton_,7,1);
        root->addWidget(panel);
        auto *note = new QLabel("Автозапуск агента и окна независимы. Для работы Telegram после перезагрузки включите автозапуск агента. Окно можно не запускать: служба будет работать в фоне. Уведомления Online/Offline отдельно включаются на вкладке Telegram. Если в журнале есть HTTP 409 Conflict, один Bot Token используется несколькими агентами: до появления Relay каждому компьютеру нужен отдельный токен.");
        note->setObjectName("muted"); note->setWordWrap(true); root->addWidget(note); root->addStretch();
        connect(saveUiButton_,&QPushButton::clicked,this,[this]{saveUiPreferences();});
        connect(saveStartupButton_,&QPushButton::clicked,this,[this]{saveStartupPreferences();});
        return w;
    }

    QWidget *makeAbout() {
        auto *w = new QWidget; auto *root = new QVBoxLayout(w); root->setContentsMargins(28,26,28,24);
        auto *h = new QLabel("NexusPC Control for Linux"); h->setObjectName("pageTitle"); root->addWidget(h);
        auto *body = new QLabel("0.5.0 Beta\n\nНативный интерфейс Qt 6.\nСистемная статистика, Telegram Bot API и диагностика.\n\nLinux-агент не использует Telegram Desktop, tdata, MTProto или пользовательские session-файлы.\n\nGUI умеет управлять установленной пользовательской службой systemd; если служба активна, второй процесс агента не запускается."); body->setObjectName("infoText"); body->setWordWrap(true); root->addWidget(body); root->addStretch(); return w;
    }

    static QString styleSheetForTheme(int theme) {
        if (theme == 1) return QString::fromUtf8(R"(
            QMainWindow,QWidget { background:#f3f6fb; color:#1e293b; font-family:'Inter','Noto Sans',sans-serif; font-size:13px; }
            #sidebar { background:#e8eef6; border-right:1px solid #d5deea; }
            #brand { color:#17263d; font-size:21px; font-weight:800; letter-spacing:1px; padding:4px 8px; }
            #navigation { background:transparent; border:0; outline:0; color:#52647d; }
            #navigation::item { padding:13px 12px; border-radius:8px; margin:2px 0; }
            #navigation::item:selected { background:#d6e8fa; color:#14548c; font-weight:700; }
            #pageTitle { font-size:26px; font-weight:750; color:#17263d; }
            #muted { color:#65758b; }
            #metricCard,#panel { background:#ffffff; border:1px solid #d5deea; border-radius:13px; }
            #metricValue { font-size:34px; font-weight:750; color:#17263d; }
            QProgressBar { background:#e7edf5; border:0; border-radius:3px; }
            QProgressBar::chunk { background:#278bc9; border-radius:3px; }
            #infoText { color:#293b52; font-size:14px; }
            #statusPill { background:#fff1d6; color:#86550a; border-radius:10px; padding:8px 12px; font-size:11px; font-weight:800; }
            #statusPill[running="true"] { background:#d9f4e8; color:#176442; }
            QPushButton { background:#e7edf5; border:1px solid #cbd6e5; border-radius:8px; padding:11px 16px; color:#20334b; }
            QPushButton:hover { background:#dce7f3; } QPushButton#primary { background:#147eb8; border-color:#147eb8; font-weight:700; color:#ffffff; }
            QPushButton#primary:hover { background:#096da7; }
            QLineEdit,QSpinBox,QComboBox,QTableWidget { background:#ffffff; border:1px solid #cbd6e5; border-radius:7px; padding:9px; color:#1e293b; selection-background-color:#b9daf5; }
            QHeaderView::section { background:#e7edf5; color:#40536d; border:0; padding:8px; }
            QTableWidget { gridline-color:#e1e7ef; }
            #warning { color:#77520d; background:#fff4d8; border:1px solid #ecd7a5; border-radius:9px; padding:13px; }
        )");
        return QString::fromUtf8(R"(
            QMainWindow,QWidget { background:#0b1120; color:#e7edf7; font-family:'Inter','Noto Sans',sans-serif; font-size:13px; }
            #sidebar { background:#080e1a; border-right:1px solid #1e2b40; }
            #brand { color:#f3f7ff; font-size:21px; font-weight:800; letter-spacing:1px; padding:4px 8px; }
            #navigation { background:transparent; border:0; outline:0; color:#93a4bd; }
            #navigation::item { padding:13px 12px; border-radius:8px; margin:2px 0; }
            #navigation::item:selected { background:#172a45; color:#75c5ff; font-weight:700; }
            #pageTitle { font-size:26px; font-weight:750; color:#f4f7fc; }
            #muted { color:#8292aa; }
            #metricCard,#panel { background:#111c2e; border:1px solid #23344c; border-radius:13px; }
            #metricValue { font-size:34px; font-weight:750; color:#f4f8ff; }
            QProgressBar { background:#1b2b42; border:0; border-radius:3px; }
            QProgressBar::chunk { background:#37a9ed; border-radius:3px; }
            #infoText { color:#d5dfed; font-size:14px; }
            #statusPill { background:#352b1b; color:#ffc66d; border-radius:10px; padding:8px 12px; font-size:11px; font-weight:800; }
            #statusPill[running="true"] { background:#12372d; color:#66e2ad; }
            QPushButton { background:#1a2940; border:1px solid #2b405e; border-radius:8px; padding:11px 16px; color:#e7edf7; }
            QPushButton:hover { background:#233955; } QPushButton#primary { background:#087fbe; border-color:#159bdf; font-weight:700; }
            QPushButton#primary:hover { background:#0a94d8; }
            QLineEdit,QSpinBox,QComboBox,QTableWidget { background:#0d1727; border:1px solid #2a3c56; border-radius:7px; padding:9px; color:#e7edf7; selection-background-color:#17699b; }
            QHeaderView::section { background:#17263a; color:#aabbd1; border:0; padding:8px; }
            QTableWidget { gridline-color:#1c2a3d; }
            #warning { color:#f3c878; background:#302819; border:1px solid #5a4524; border-radius:9px; padding:13px; }
        )");
    }

    void loadUiPreferences() {
        QSettings prefs(QSettings::IniFormat, QSettings::UserScope, "NexusPC", "NexusPCControl");
        const int theme = std::clamp(prefs.value("ui/theme", 0).toInt(), 0, 1);
        const int requestedRefresh = prefs.value("ui/refreshIntervalMs", 1200).toInt();
        const int refreshMs = (requestedRefresh == 2000 || requestedRefresh == 5000) ? requestedRefresh : 1200;
        animationsEnabled_ = prefs.value("ui/animations", true).toBool();
        if (cpu_) cpu_->animationsEnabled = animationsEnabled_;
        if (ram_) ram_->animationsEnabled = animationsEnabled_;
        loadingUiPreferences_ = true;
        if (themeChoice_) themeChoice_->setCurrentIndex(theme);
        if (refreshChoice_) {
            const int index = refreshChoice_->findData(refreshMs);
            refreshChoice_->setCurrentIndex(index >= 0 ? index : 0);
        }
        if (animationsCheck_) animationsCheck_->setChecked(animationsEnabled_);
        loadingUiPreferences_ = false;
        refreshIntervalMs_ = refreshMs;
        refresh_.start(refreshIntervalMs_);
        setStyleSheet(styleSheetForTheme(theme));
        loadStartupPreferences();
    }

    void saveUiPreferences() {
        if (loadingUiPreferences_ || !themeChoice_ || !refreshChoice_ || !animationsCheck_) return;
        const int theme = std::clamp(themeChoice_->currentData().toInt(), 0, 1);
        const int refreshMs = refreshChoice_->currentData().toInt();
        if (refreshMs != 1200 && refreshMs != 2000 && refreshMs != 5000) {
            QMessageBox::warning(this, "Настройки интерфейса", "Выбран недопустимый интервал обновления.");
            return;
        }
        QSettings prefs(QSettings::IniFormat, QSettings::UserScope, "NexusPC", "NexusPCControl");
        prefs.setValue("ui/theme", theme);
        prefs.setValue("ui/refreshIntervalMs", refreshMs);
        prefs.setValue("ui/animations", animationsCheck_->isChecked());
        prefs.sync();
        if (prefs.status() != QSettings::NoError) {
            QMessageBox::critical(this, "Настройки интерфейса", "Не удалось сохранить настройки интерфейса. Проверьте права пользовательского каталога.");
            return;
        }
        animationsEnabled_ = animationsCheck_->isChecked();
        if (cpu_) cpu_->animationsEnabled = animationsEnabled_;
        if (ram_) ram_->animationsEnabled = animationsEnabled_;
        refreshIntervalMs_ = refreshMs;
        refresh_.start(refreshIntervalMs_);
        setStyleSheet(styleSheetForTheme(theme));
        QMessageBox::information(this, "Настройки интерфейса", "Настройки интерфейса сохранены.");
    }

    static QString guiAutostartFilePath() {
        QString configRoot = QStandardPaths::writableLocation(QStandardPaths::ConfigLocation);
        if (configRoot.isEmpty()) configRoot = QDir::homePath() + "/.config";
        return configRoot + "/autostart/nexus-pc-control.desktop";
    }

    static QString desktopExecQuote(QString value) {
        value.replace("\\", "\\\\");
        value.replace("\"", "\\\"");
        value.replace("`", "\\`");
        value.replace("$", "\\$");
        value.replace("%", "%%");
        return "\"" + value + "\"";
    }

    bool writeGuiAutostartFile(QString& error) {
        const QString executable = QCoreApplication::applicationFilePath();
        if (executable.isEmpty() || !QFileInfo::exists(executable)) {
            error = "Не удалось определить установленный исполняемый файл GUI.";
            return false;
        }
        const QString directory = QFileInfo(guiAutostartFilePath()).absolutePath();
        if (!QDir().mkpath(directory)) {
            error = "Не удалось создать каталог ~/.config/autostart.";
            return false;
        }
        const QString quoted = desktopExecQuote(executable);
        const QString contents =
            "[Desktop Entry]\n"
            "Type=Application\n"
            "Version=1.0\n"
            "Name=NexusPC Control\n"
            "Comment=NexusPC Control Center\n"
            "Exec=" + quoted + "\n"
            "Terminal=false\n"
            "X-GNOME-Autostart-enabled=true\n";
        QSaveFile file(guiAutostartFilePath());
        if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
            error = "Не удалось открыть файл автозапуска: " + file.errorString();
            return false;
        }
        const QByteArray data = contents.toUtf8();
        if (file.write(data) != data.size()) {
            error = "Не удалось полностью записать файл автозапуска: " + file.errorString();
            file.cancelWriting();
            return false;
        }
        file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
        if (!file.commit()) {
            error = "Не удалось сохранить файл автозапуска: " + file.errorString();
            return false;
        }
        return true;
    }

    void loadStartupPreferences() {
        refreshSystemdState(true);
        loadingStartupPreferences_ = true;
        if (agentAutostartCheck_) {
            agentAutostartCheck_->setChecked(systemdEnabled_);
            agentAutostartCheck_->setEnabled(systemdLoaded_);
            if (!systemdLoaded_) agentAutostartCheck_->setToolTip("Пользовательская служба не установлена. Повторно запустите установщик NexusPC.");
        }
        if (guiAutostartCheck_) guiAutostartCheck_->setChecked(QFileInfo::exists(guiAutostartFilePath()));
        loadingStartupPreferences_ = false;
    }

    void saveStartupPreferences() {
        if (loadingStartupPreferences_ || !agentAutostartCheck_ || !guiAutostartCheck_) return;
        QString error;
        if (agentAutostartCheck_->isChecked()) {
            std::string configError;
            if (!store_.Load(configError)) {
                QMessageBox::critical(this, "Автозапуск агента", QString::fromStdString(configError));
                loadStartupPreferences();
                return;
            }
            if (store_.Get().token.empty()) {
                QMessageBox::warning(this, "Нужна настройка Telegram", "Сначала сохраните Bot Token на вкладке Telegram. Без токена агент не сможет подключиться.");
                loadStartupPreferences();
                return;
            }
            refreshSystemdState(true);
            if (!systemdLoaded_) {
                QMessageBox::critical(this, "Служба не установлена", "Не найден nexuspc-control.service. Повторно запустите установщик NexusPC из исходной папки.");
                loadStartupPreferences();
                return;
            }
            QByteArray output;
            if (!callSystemctl({"--user", "enable", "--now", "nexuspc-control.service"}, &output, 10000)) {
                QMessageBox::critical(this, "Автозапуск агента", "Не удалось включить и запустить systemd-службу. Выполните в терминале:\n\nsystemctl --user status nexuspc-control.service\n\njournalctl --user -u nexuspc-control.service -n 50 --no-pager");
                loadStartupPreferences();
                return;
            }
        } else {
            refreshSystemdState(true);
            if (systemdLoaded_ && !callSystemctl({"--user", "disable", "nexuspc-control.service"}, nullptr, 5000)) {
                QMessageBox::critical(this, "Автозапуск агента", "Не удалось отключить автозапуск systemd-службы.");
                loadStartupPreferences();
                return;
            }
        }

        if (guiAutostartCheck_->isChecked()) {
            if (!writeGuiAutostartFile(error)) {
                QMessageBox::critical(this, "Автозапуск приложения", error);
                loadStartupPreferences();
                return;
            }
        } else {
            const QString path = guiAutostartFilePath();
            if (QFileInfo::exists(path) && !QFile::remove(path)) {
                QMessageBox::critical(this, "Автозапуск приложения", "Не удалось удалить файл " + path);
                loadStartupPreferences();
                return;
            }
        }
        loadStartupPreferences();
        refreshStats();
        QMessageBox::information(this, "Автозапуск сохранён",
            QString("Настройки применены.\n\nTelegram-агент: %1\nОкно NexusPC: %2\n\nОтключение автозапуска агента не останавливает уже работающую службу в текущем сеансе.")
                .arg(agentAutostartCheck_->isChecked() ? "включён" : "выключен")
                .arg(guiAutostartCheck_->isChecked() ? "включено" : "выключено"));
    }

    void showAgentJournal() {
        QProcess process;
        process.start("journalctl", {"--user", "-u", "nexuspc-control.service", "-n", "60", "--no-pager"});
        if (!process.waitForStarted(1000)) {
            QMessageBox::warning(this, "Журнал агента", "Не удалось запустить journalctl. Проверьте, что systemd и journal доступны в вашей сессии.");
            return;
        }
        if (!process.waitForFinished(4000)) {
            process.kill();
            process.waitForFinished(500);
            QMessageBox::warning(this, "Журнал агента", "Чтение журнала превысило лимит времени.");
            return;
        }
        const QString output = QString::fromLocal8Bit(process.readAllStandardOutput() + process.readAllStandardError()).trimmed();
        QDialog dialog(this);
        dialog.setWindowTitle("Журнал Telegram-агента");
        dialog.resize(850, 560);
        auto *layout = new QVBoxLayout(&dialog);
        auto *viewer = new QPlainTextEdit(&dialog);
        viewer->setReadOnly(true);
        viewer->setPlainText(output.isEmpty() ? "Журнал пуст или nexuspc-control.service ещё не запускался." : output);
        layout->addWidget(viewer);
        auto *buttons = new QHBoxLayout;
        auto *copy = new QPushButton("Скопировать журнал", &dialog);
        auto *close = new QPushButton("Закрыть", &dialog);
        connect(copy, &QPushButton::clicked, &dialog, [viewer] { QApplication::clipboard()->setText(viewer->toPlainText()); });
        connect(close, &QPushButton::clicked, &dialog, &QDialog::accept);
        buttons->addWidget(copy); buttons->addStretch(); buttons->addWidget(close);
        layout->addLayout(buttons);
        dialog.exec();
    }

    static bool callSystemctl(const QStringList& arguments, QByteArray *standardOutput = nullptr, int timeoutMs = 1800) {
        QProcess process;
        process.start("systemctl", arguments);
        if (!process.waitForStarted(500)) return false;
        if (!process.waitForFinished(timeoutMs)) {
            process.kill();
            process.waitForFinished(300);
            return false;
        }
        if (standardOutput) *standardOutput = process.readAllStandardOutput();
        return process.exitStatus() == QProcess::NormalExit && process.exitCode() == 0;
    }

    void refreshSystemdState(bool force = false) {
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        if (!force && lastSystemdCheckMs_ != 0 && now - lastSystemdCheckMs_ < 2500) return;
        lastSystemdCheckMs_ = now;
        QByteArray output;
        const bool ok = callSystemctl({"--user", "show", "--property=LoadState", "--property=ActiveState", "--property=UnitFileState", "nexuspc-control.service"}, &output, 700);
        const QString state = QString::fromLocal8Bit(output);
        systemdLoaded_ = ok && state.contains("LoadState=loaded");
        systemdActive_ = systemdLoaded_ && state.contains("ActiveState=active");
        systemdEnabled_ = systemdLoaded_ && (state.contains("UnitFileState=enabled") ||
            state.contains("UnitFileState=enabled-runtime") || state.contains("UnitFileState=linked"));
    }

    void copyDiagnosticSummary() {
        const auto snapshot = ReadSystemSnapshot();
        QString report;
        report += "NexusPC Linux 0.5.0 diagnostic summary\n";
        report += "Host: " + QString::fromStdString(snapshot.hostname) + "\n";
        report += "OS: " + QString::fromStdString(snapshot.osName) + "\n";
        report += "CPU: " + QString::number(snapshot.cpuPercent, 'f', 1) + "%\n";
        report += "RAM: " + bytes(snapshot.ramUsedBytes) + " / " + bytes(snapshot.ramTotalBytes) + "\n";
        report += "Disk free: " + bytes(snapshot.diskFreeBytes) + " / " + bytes(snapshot.diskTotalBytes) + "\n";
        report += "Uptime: " + QString::fromStdString(FormatUptime(snapshot.uptimeSeconds)) + "\n";
        report += "Telegram Bot Token: excluded\nTelegram ID: excluded\n";
        QApplication::clipboard()->setText(report);
        QMessageBox::information(this, "Диагностика", "Сводка скопирована. В ней нет Bot Token и Telegram ID, но есть имя компьютера и характеристики системы.");
    }

    void requestAgentStop(bool closeWhenFinished) {
        if (agent_.state() == QProcess::NotRunning) {
            stopRequested_ = false;
            if (agentButton_) { agentButton_->setEnabled(true); refreshStats(); }
            if (closeWhenFinished) QTimer::singleShot(0, this, [this]{ close(); });
            return;
        }
        if (closeWhenFinished) closingAfterStop_ = true;
        if (stopRequested_) return;
        stopRequested_ = true;
        if (agentButton_) { agentButton_->setEnabled(false); agentButton_->setText("Остановка агента..."); }
        agent_.terminate(); // SIGTERM asks the agent to stop its poll loop cleanly.
        QTimer::singleShot(15000, this, [this] {
            if (!stopRequested_ || agent_.state() == QProcess::NotRunning) return;
            const auto answer = QMessageBox::question(this, "Агент ещё работает",
                "Агент не завершился за 15 секунд. Принудительно завершить процесс? Это может оборвать последнее уведомление Telegram.",
                QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
            if (answer == QMessageBox::Yes && agent_.state() != QProcess::NotRunning) {
                agent_.kill();
                return;
            }
            stopRequested_ = false;
            closingAfterStop_ = false;
            if (agentButton_) agentButton_->setEnabled(true);
            refreshStats();
        });
    }

    void loadConfig() {
        std::string err; if (!store_.Load(err)) { QMessageBox::critical(this,"Ошибка конфигурации",QString::fromStdString(err)); return; }
        loading_ = true; token_->clear(); userId_->setText(store_.Get().authorizedUserId>0?QString::number(store_.Get().authorizedUserId):QString()); countdown_->setValue(store_.Get().shutdownCountdownSec);
        lifecycleNotifications_->setChecked(store_.Get().lifecycleNotificationsEnabled); resourceAlerts_->setChecked(store_.Get().resourceAlertsEnabled); loading_ = false;
    }
    void saveConfig() {
        if (loading_) return;
        std::string err;
        const QString t=token_->text().trimmed(), id=userId_->text().trimmed();
        bool ok=false; const qlonglong uid=id.toLongLong(&ok);
        if ((!t.isEmpty() && (!QRegularExpression("^[0-9]+:[A-Za-z0-9_-]+$").match(t).hasMatch() || t.size()>256)) || (!id.isEmpty() && (!ok || uid<0))) {
            QMessageBox::warning(this,"Проверка данных","Проверьте Bot Token и Telegram ID."); return;
        }
        // Reload first so a Telegram-side toggle made while the GUI was open is not overwritten.
        if (!store_.Load(err)) { QMessageBox::critical(this,"Ошибка конфигурации",QString::fromStdString(err)); return; }
        auto &c=store_.Edit(); if (!t.isEmpty()) c.token=t.toStdString(); c.authorizedUserId=id.isEmpty()?0:uid; c.shutdownCountdownSec=countdown_->value();
        c.lifecycleNotificationsEnabled=lifecycleNotifications_->isChecked(); c.resourceAlertsEnabled=resourceAlerts_->isChecked();
        if (!store_.Save(err)) { QMessageBox::critical(this,"Ошибка сохранения",QString::fromStdString(err)); return; }
        token_->clear();
        refreshSystemdState(true);
        const bool agentRunning = agent_.state()!=QProcess::NotRunning || systemdActive_;
        QMessageBox::information(this,"Сохранено", agentRunning
            ? "Настройки сохранены. Агент уже работает; перезапустите Telegram-агент, чтобы применить изменения."
            : "Настройки сохранены. Поле токена очищено из интерфейса.");
    }
    void toggleAgent() {
        refreshSystemdState(true);
        if (agent_.state()!=QProcess::NotRunning) { requestAgentStop(false); return; }
        if (systemdLoaded_) {
            if (!systemdActive_ && store_.Get().token.empty()) {
                QMessageBox::information(this,"Нужна настройка","Сначала укажите Bot Token на вкладке Telegram.");
                return;
            }
            const QString action = systemdActive_ ? "stop" : "start";
            if (!callSystemctl({"--user", action, "nexuspc-control.service"}, nullptr, 5000)) {
                QMessageBox::critical(this, "systemd", "Не удалось выполнить " + action + " для nexuspc-control.service. Проверьте: systemctl --user status nexuspc-control.service");
            }
            refreshSystemdState(true);
            refreshStats();
            return;
        }
        if (store_.Get().token.empty()) { QMessageBox::information(this,"Нужна настройка","Сначала укажите Bot Token на вкладке Telegram."); return; }
        const QString exe=QCoreApplication::applicationDirPath()+"/nexus-pc-control";
        if (!QFileInfo::exists(exe)) { QMessageBox::critical(this,"Файл не найден","Рядом с GUI должен находиться nexus-pc-control."); return; }
        agent_.setProgram(exe); agent_.setArguments({}); agent_.setProcessChannelMode(QProcess::SeparateChannels); agent_.start();
        if (!agent_.waitForStarted(1500)) QMessageBox::critical(this,"Не удалось запустить",agent_.errorString());
        refreshStats();
    }

    void closeEvent(QCloseEvent *event) override {
        refreshSystemdState(true);
        if (systemdActive_) {
            const auto answer = QMessageBox::question(this, "Агент работает через systemd",
                "Закрыть только окно и оставить Telegram-агент работать в фоне?\n\n"
                "Да — оставить службу работающей.\nНет — остановить службу и закрыть окно.",
                QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel, QMessageBox::Yes);
            if (answer == QMessageBox::Cancel) { event->ignore(); return; }
            if (answer == QMessageBox::No) {
                if (!callSystemctl({"--user", "stop", "nexuspc-control.service"}, nullptr, 5000)) {
                    QMessageBox::critical(this, "systemd", "Не удалось остановить nexuspc-control.service. Окно оставлено открытым.");
                    event->ignore();
                    return;
                }
            }
            event->accept();
            return;
        }
        if (agent_.state() != QProcess::NotRunning) {
            event->ignore();
            if (stopRequested_) { closingAfterStop_ = true; return; }
            const auto answer = QMessageBox::question(this, "Telegram-агент работает",
                "Перед закрытием остановить Telegram-агент?", QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes);
            if (answer == QMessageBox::Yes) requestAgentStop(true);
            return;
        }
        event->accept();
    }
    void refreshProcesses() {
        const auto rows=ReadTopProcesses(20); processTable_->setRowCount(static_cast<int>(rows.size()));
        for (int i=0;i<static_cast<int>(rows.size());++i) { const auto &p=rows[static_cast<std::size_t>(i)]; const QStringList vals{QString::number(p.pid),QString::fromStdString(p.name),QString::number(p.cpuPercent,'f',1),QString::number(p.ramMiB,'f',1)}; for(int c=0;c<4;++c) processTable_->setItem(i,c,new QTableWidgetItem(vals[c])); }
    }
    void refreshStats() {
        const auto s=ReadSystemSnapshot(); cpu_->setMetric(s.cpuPercent,QString::number(s.cpuPercent,'f',0)+"%",QString::number(s.cpuThreads)+" логических потоков");
        ram_->setMetric(s.ramPercent,QString::number(s.ramPercent,'f',0)+"%",bytes(s.ramUsedBytes)+" из "+bytes(s.ramTotalBytes));
        hostLabel_->setText("Компьютер: "+QString::fromStdString(s.hostname)); osLabel_->setText("ОС: "+QString::fromStdString(s.osName)); uptimeLabel_->setText("Аптайм: "+QString::fromStdString(FormatUptime(s.uptimeSeconds))); diskLabel_->setText("Корневой диск: "+bytes(s.diskTotalBytes-s.diskFreeBytes)+" / "+bytes(s.diskTotalBytes));
        refreshSystemdState();
        const bool childRunning=agent_.state()!=QProcess::NotRunning;
        const bool running=childRunning || systemdActive_;
        agentStatus_->setText(systemdActive_?"АГЕНТ РАБОТАЕТ • SYSTEMD":(running?"АГЕНТ РАБОТАЕТ":"АГЕНТ ОСТАНОВЛЕН"));
        agentStatus_->setProperty("running",running); agentStatus_->style()->unpolish(agentStatus_); agentStatus_->style()->polish(agentStatus_);
        if (stopRequested_) agentButton_->setText("Остановка агента...");
        else agentButton_->setText(running?"Остановить Telegram-агент":"Запустить Telegram-агент");
        if (systemdActive_) logLabel_->setText("Telegram-агент работает через systemd. После входа в систему он запускается независимо от окна NexusPC.");
        else if (systemdEnabled_) logLabel_->setText("Автозапуск systemd включён, но служба сейчас не активна. Откройте «Журнал агента»: там будет причина (например, неверный токен или HTTP 409 Conflict).");
        else if (agent_.state()==QProcess::NotRunning && agent_.exitStatus()==QProcess::CrashExit) logLabel_->setText("Агент аварийно завершился. Проверьте конфигурацию и кнопку «Журнал агента».");
    }
public:
    MainWindow() {
        setWindowTitle("NexusPC Control"); resize(1120,760); setMinimumSize(850,600);
        std::string err; (void)store_.Load(err);
        auto *central=new QWidget; auto *layout=new QHBoxLayout(central); layout->setContentsMargins(0,0,0,0); layout->setSpacing(0);
        auto *side=new QFrame; side->setObjectName("sidebar"); side->setFixedWidth(220); auto *sl=new QVBoxLayout(side); sl->setContentsMargins(16,24,16,18); sl->setSpacing(12);
        auto *brand=new QLabel("NEXUSPC\n<small>CONTROL CENTER</small>"); brand->setObjectName("brand"); sl->addWidget(brand); sl->addSpacing(14);
        nav_=new QListWidget; nav_->setObjectName("navigation"); for(const auto &x: {"Обзор","Telegram","Диагностика","Настройки","О программе"}) nav_->addItem(x); nav_->setCurrentRow(0); sl->addWidget(nav_); auto *foot=new QLabel("LINUX • BETA 0.5.0"); foot->setObjectName("muted"); sl->addWidget(foot);
        pages_=new QStackedWidget; pages_->addWidget(makeDashboard()); pages_->addWidget(makeTelegram()); pages_->addWidget(makeDiagnostics()); pages_->addWidget(makeSettings()); pages_->addWidget(makeAbout());
        layout->addWidget(side); layout->addWidget(pages_,1); setCentralWidget(central);
        connect(nav_,&QListWidget::currentRowChanged,this,[this](int row){switchPage(row);});
        connect(&refresh_,&QTimer::timeout,this,[this]{refreshStats();}); refresh_.start(1200); refreshStats(); loadConfig();
        connect(&agent_,&QProcess::readyReadStandardError,this,[this]{const QByteArray b=agent_.readAllStandardError(); if(!b.isEmpty()) logLabel_->setText(QString::fromUtf8(b).trimmed().right(500));});
        connect(&agent_,&QProcess::finished,this,[this]{
            const bool shouldClose = closingAfterStop_;
            stopRequested_ = false;
            if (agentButton_) agentButton_->setEnabled(true);
            refreshStats();
            if (shouldClose) QTimer::singleShot(0, this, [this]{ close(); });
        });
        loadUiPreferences();
    }
};
}

int main(int argc,char **argv){ QApplication app(argc,argv); QApplication::setApplicationName("NexusPC Control"); MainWindow w; w.show(); return app.exec(); }
