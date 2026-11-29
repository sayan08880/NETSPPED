
#include <QApplication>
#include <QMainWindow>
#include <QWidget>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QFrame>
#include <QProgressBar>
#include <QThread>
#include <QProcess>
#include <QRegularExpression>
#include <QTimer>
#include <QFont>
#include <QMetaType>

#include <curl/curl.h>

#include <string>
#include <atomic>
#include <memory>
#include <algorithm>

// ======================================
// CURL HELPERS
// ======================================

static size_t discardData(
    void *ptr, size_t size, size_t nmemb, void *userdata
) {
    return size * nmemb;
}

static size_t receiveText(
    void *ptr, size_t size, size_t nmemb, void *userdata
) {
    auto *output = static_cast<std::string *>(userdata);
    output->append(static_cast<char *>(ptr), size * nmemb);
    return size * nmemb;
}

// ======================================
// SPEED TEST WORKER
// ======================================

class SpeedWorker : public QObject {

    Q_OBJECT

public:

    explicit SpeedWorker(bool liveMode)
    : liveMode(liveMode) {}

    void stop() {
        stopped.store(true);
    }

public slots:

    void runTest() {

        int cycle = 0;

        do {

            if (stopped.load())
                break;

            cycle++;

            emit statusChanged("DETECTING NETWORK INFORMATION...");

            QString isp = getISP();
            QString interface = getInterface();

            if (stopped.load())
                break;

            emit statusChanged("TESTING PING AND JITTER...");

            QString ping = "UNAVAILABLE";
            QString jitter = "UNAVAILABLE";

            QProcess process;

            process.start(
                "ping",
                QStringList() << "-n" << "-c" << "5"
                << "-W" << "2" << "1.1.1.1"
            );

            process.waitForFinished(15000);

            QString pingOutput =
            process.readAllStandardOutput();

            QRegularExpression regex(
                R"(= ([0-9.]+)/([0-9.]+)/([0-9.]+)/([0-9.]+) ms)"
            );

            auto match = regex.match(pingOutput);

            if (match.hasMatch()) {
                ping = match.captured(2) + " MS";
                jitter = match.captured(4) + " MS";
            }

            if (stopped.load())
                break;

            emit statusChanged("TESTING DOWNLOAD SPEED...");

            const char *downloadUrl =
                liveMode
                ? "https://speed.cloudflare.com/__down?bytes=5000000"
                : "https://speed.cloudflare.com/__down?bytes=25000000";

            double download = testSpeed(
                downloadUrl,
                false
            );

            if (stopped.load())
                break;

            emit statusChanged("TESTING UPLOAD SPEED...");

            double upload = testUpload(
                liveMode ? 2000000 : 10000000
            );

            QString downText =
            download >= 0
            ? QString::number(download, 'f', 2) + " MBPS"
            : "TEST FAILED";

            QString upText =
            upload >= 0
            ? QString::number(upload, 'f', 2) + " MBPS"
            : "TEST FAILED";

            emit testUpdated(
                downText,
                upText,
                ping,
                jitter,
                isp.toUpper(),
                             interface.toUpper(),
                             cycle
            );

            if (!liveMode)
                break;

            emit statusChanged(
                "LIVE TEST RUNNING - CYCLE " +
                QString::number(cycle)
            );

            // Wait between live cycles, but allow stop requests.
            for (int i = 0; i < 20; i++) {

                if (stopped.load())
                    break;

                QThread::msleep(100);
            }

        } while (liveMode && !stopped.load());

        emit workerFinished();
    }

signals:

    void statusChanged(QString message);

    void testUpdated(
        QString download,
        QString upload,
        QString ping,
        QString jitter,
        QString isp,
        QString interface,
        int cycle
    );

    void workerFinished();

private:

    bool liveMode;

    std::atomic<bool> stopped{false};

    QString getISP() {

        CURL *curl = curl_easy_init();

        if (!curl)
            return "UNKNOWN";

        std::string response;

        curl_easy_setopt(
            curl,
            CURLOPT_URL,
            "https://ipinfo.io/org"
        );

        curl_easy_setopt(
            curl,
            CURLOPT_WRITEFUNCTION,
            receiveText
        );

        curl_easy_setopt(
            curl,
            CURLOPT_WRITEDATA,
            &response
        );

        curl_easy_setopt(curl, CURLOPT_TIMEOUT, 8L);
        curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
        curl_easy_setopt(curl, CURLOPT_USERAGENT, "NETSPEED/1.0");

        CURLcode result = curl_easy_perform(curl);

        curl_easy_cleanup(curl);

        if (result != CURLE_OK || response.empty())
            return "UNKNOWN";

        return QString::fromStdString(response).trimmed();
    }

    QString getInterface() {

        QProcess process;

        process.start(
            "ip",
            QStringList() << "route" << "get" << "1.1.1.1"
        );

        process.waitForFinished(3000);

        QString output = process.readAllStandardOutput();

        QRegularExpression regex(R"(\bdev\s+(\S+))");

        auto match = regex.match(output);

        if (match.hasMatch())
            return match.captured(1);

        return "UNKNOWN";
    }

    double testSpeed(const char *url, bool upload) {

        CURL *curl = curl_easy_init();

        if (!curl)
            return -1;

        curl_easy_setopt(curl, CURLOPT_URL, url);

        curl_easy_setopt(
            curl,
            CURLOPT_WRITEFUNCTION,
            discardData
        );

        curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
        curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 10L);
        curl_easy_setopt(curl, CURLOPT_TIMEOUT, 60L);
        curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
        curl_easy_setopt(curl, CURLOPT_USERAGENT, "NETSPEED/1.0");

        CURLcode result = curl_easy_perform(curl);

        double speed = -1;

        if (result == CURLE_OK) {

            long status = 0;

            curl_easy_getinfo(
                curl,
                CURLINFO_RESPONSE_CODE,
                &status
            );

            if (status >= 200 && status < 300) {

                curl_off_t bytesPerSecond = 0;

                curl_easy_getinfo(
                    curl,
                    CURLINFO_SPEED_DOWNLOAD_T,
                    &bytesPerSecond
                );

                speed = bytesPerSecond * 8.0 / 1000000.0;
            }
        }

        curl_easy_cleanup(curl);

        return speed;
    }

    double testUpload(long uploadSize) {

        CURL *curl = curl_easy_init();

        if (!curl)
            return -1;

        std::unique_ptr<char[]> buffer(
            new char[uploadSize]()
        );

        curl_easy_setopt(
            curl,
            CURLOPT_URL,
            "https://speed.cloudflare.com/__up"
        );

        curl_easy_setopt(curl, CURLOPT_POST, 1L);

        curl_easy_setopt(
            curl,
            CURLOPT_POSTFIELDS,
            buffer.get()
        );

        curl_easy_setopt(
            curl,
            CURLOPT_POSTFIELDSIZE_LARGE,
            (curl_off_t)uploadSize
        );

        curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 10L);
        curl_easy_setopt(curl, CURLOPT_TIMEOUT, 60L);
        curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
        curl_easy_setopt(curl, CURLOPT_USERAGENT, "NETSPEED/1.0");

        CURLcode result = curl_easy_perform(curl);

        double speed = -1;

        if (result == CURLE_OK) {

            long status = 0;

            curl_easy_getinfo(
                curl,
                CURLINFO_RESPONSE_CODE,
                &status
            );

            if (status >= 200 && status < 300) {

                curl_off_t bytesPerSecond = 0;

                curl_easy_getinfo(
                    curl,
                    CURLINFO_SPEED_UPLOAD_T,
                    &bytesPerSecond
                );

                speed = bytesPerSecond * 8.0 / 1000000.0;
            }
        }

        curl_easy_cleanup(curl);

        return speed;
    }
};

// ======================================
// MAIN WINDOW
// ======================================

class MainWindow : public QMainWindow {

    Q_OBJECT

public:

    MainWindow() {

        setWindowTitle("NETSPEED - INTERNET SPEED TEST");

        setMinimumSize(760, 620);
        resize(900, 700);

        QWidget *central = new QWidget;
        setCentralWidget(central);

        central->setStyleSheet(
            "QWidget {"
            "background-color: #0B1020;"
            "color: #FFFFFF;"
            "font-family: 'Inter', 'Noto Sans';"
            "}"
        );

        QVBoxLayout *mainLayout = new QVBoxLayout(central);

        mainLayout->setContentsMargins(35, 30, 35, 30);
        mainLayout->setSpacing(18);

        // HEADER

        QHBoxLayout *header = new QHBoxLayout;

        QLabel *logo = new QLabel("NETSPEED");

        logo->setStyleSheet(
            "font-size: 28px;"
            "font-weight: 800;"
            "color: #FFFFFF;"
            "letter-spacing: 2px;"
        );

        QLabel *version = new QLabel("DESKTOP 1.0");

        version->setStyleSheet(
            "color: #8290A8;"
            "font-size: 11px;"
        );

        header->addWidget(logo);
        header->addStretch();
        header->addWidget(version);

        mainLayout->addLayout(header);

        // STATUS

        statusLabel = new QLabel(
            "READY TO TEST YOUR CONNECTION"
        );

        statusLabel->setAlignment(Qt::AlignCenter);

        statusLabel->setStyleSheet(
            "color: #94A3B8;"
            "font-size: 13px;"
        );

        mainLayout->addWidget(statusLabel);

        // SPEED CARDS

        QGridLayout *speedLayout = new QGridLayout;

        speedLayout->setSpacing(18);

        downloadValue = new QLabel("--");
        uploadValue = new QLabel("--");

        speedLayout->addWidget(
            createCard("DOWNLOAD", downloadValue, "#32A7FF"),
                               0, 0
        );

        speedLayout->addWidget(
            createCard("UPLOAD", uploadValue, "#A78BFA"),
                               0, 1
        );

        mainLayout->addLayout(speedLayout);

        // PING AND JITTER

        QGridLayout *details = new QGridLayout;

        pingValue = new QLabel("--");
        jitterValue = new QLabel("--");

        details->addWidget(
            createSmallCard("PING", pingValue),
                           0, 0
        );

        details->addWidget(
            createSmallCard("JITTER", jitterValue),
                           0, 1
        );

        mainLayout->addLayout(details);

        // NETWORK INFORMATION

        QFrame *networkCard = new QFrame;

        networkCard->setStyleSheet(cardStyle());

        QVBoxLayout *networkLayout =
        new QVBoxLayout(networkCard);

        QLabel *networkTitle =
        new QLabel("NETWORK INFORMATION");

        networkTitle->setStyleSheet(
            "font-size: 12px;"
            "font-weight: bold;"
            "color: #8290A8;"
        );

        ispValue = new QLabel("NOT DETECTED");
        interfaceValue = new QLabel("NOT DETECTED");

        networkLayout->addWidget(networkTitle);

        networkLayout->addWidget(
            makeInfoRow("INTERNET PROVIDER", ispValue)
        );

        networkLayout->addWidget(
            makeInfoRow("INTERFACE", interfaceValue)
        );

        mainLayout->addWidget(networkCard);

        // PROGRESS

        progress = new QProgressBar;

        progress->setRange(0, 0);
        progress->setTextVisible(false);
        progress->hide();

        progress->setStyleSheet(
            "QProgressBar {"
            "background: #202A40;"
            "border: none;"
            "border-radius: 5px;"
            "height: 7px;"
            "}"
            "QProgressBar::chunk {"
            "background: #538BFF;"
            "border-radius: 5px;"
            "}"
        );

        mainLayout->addWidget(progress);

        // BUTTONS

        QHBoxLayout *buttonLayout = new QHBoxLayout;

        testButton = new QPushButton("TEST SPEED");

        liveButton = new QPushButton("LIVE TEST");

        styleButton(testButton, "#3867F5");
        styleButton(liveButton, "#8855E8");

        buttonLayout->addWidget(testButton);
        buttonLayout->addWidget(liveButton);

        mainLayout->addLayout(buttonLayout);

        mainLayout->addStretch();

        // FOOTER

        QLabel *footer = new QLabel(
            "SAYAN MAHALANABISH"
        );

        footer->setAlignment(Qt::AlignCenter);

        footer->setStyleSheet(
            "color: #536078;"
            "font-size: 11px;"
        );

        mainLayout->addWidget(footer);

        // CONNECTIONS

        connect(
            testButton,
            &QPushButton::clicked,
            this,
            [this]() {
                startTest(false);
            }
        );

        connect(
            liveButton,
            &QPushButton::clicked,
            this,
            [this]() {

                if (running && liveMode) {
                    stopTest();
                } else {
                    startTest(true);
                }
            }
        );
    }

    ~MainWindow() override {

        if (worker)
            worker->stop();

        if (thread) {
            thread->quit();
            thread->wait();
        }
    }

private:

    QLabel *downloadValue;
    QLabel *uploadValue;
    QLabel *pingValue;
    QLabel *jitterValue;
    QLabel *ispValue;
    QLabel *interfaceValue;
    QLabel *statusLabel;

    QPushButton *testButton;
    QPushButton *liveButton;

    QProgressBar *progress;

    QThread *thread = nullptr;
    SpeedWorker *worker = nullptr;

    bool running = false;
    bool liveMode = false;

    QString cardStyle() {

        return
        "QFrame {"
        "background-color: #151E31;"
        "border: 1px solid #293650;"
        "border-radius: 18px;"
        "}";
    }

    void styleButton(
        QPushButton *button,
        const QString &color
    ) {

        button->setCursor(Qt::PointingHandCursor);
        button->setMinimumHeight(55);

        button->setStyleSheet(
            "QPushButton {"
            "background: " + color + ";"
            "border: none;"
            "border-radius: 14px;"
            "font-size: 14px;"
            "font-weight: bold;"
            "color: white;"
            "}"
            "QPushButton:hover {"
            "background: #527DFF;"
            "}"
            "QPushButton:disabled {"
            "background: #30394D;"
            "color: #8A94A8;"
            "}"
        );
    }

    QWidget *createCard(
        QString title,
        QLabel *value,
        QString accent
    ) {

        QFrame *card = new QFrame;

        card->setStyleSheet(cardStyle());

        QVBoxLayout *layout = new QVBoxLayout(card);

        layout->setContentsMargins(22, 24, 22, 24);

        QLabel *heading = new QLabel(title);

        heading->setStyleSheet(
            "color: #94A3B8;"
            "font-size: 12px;"
            "font-weight: bold;"
            "letter-spacing: 2px;"
        );

        value->setText("--");

        value->setStyleSheet(
            "font-size: 38px;"
            "font-weight: 800;"
            "color: " + accent + ";"
        );

        QLabel *unit = new QLabel("MBPS");

        unit->setStyleSheet(
            "font-size: 13px;"
            "color: #8290A8;"
        );

        layout->addWidget(heading);
        layout->addSpacing(12);
        layout->addWidget(value);
        layout->addWidget(unit);

        return card;
    }

    QWidget *createSmallCard(
        QString title,
        QLabel *value
    ) {

        QFrame *card = new QFrame;

        card->setStyleSheet(cardStyle());

        QVBoxLayout *layout = new QVBoxLayout(card);

        layout->setContentsMargins(20, 18, 20, 18);

        QLabel *heading = new QLabel(title);

        heading->setStyleSheet(
            "color: #94A3B8;"
            "font-size: 11px;"
            "font-weight: bold;"
        );

        value->setStyleSheet(
            "font-size: 24px;"
            "font-weight: bold;"
            "color: #FFFFFF;"
        );

        layout->addWidget(heading);
        layout->addWidget(value);

        return card;
    }

    QWidget *makeInfoRow(
        QString title,
        QLabel *value
    ) {

        QWidget *row = new QWidget;

        QHBoxLayout *layout = new QHBoxLayout(row);

        layout->setContentsMargins(0, 5, 0, 5);

        QLabel *label = new QLabel(title);

        label->setStyleSheet(
            "color: #8290A8;"
            "font-size: 13px;"
        );

        value->setStyleSheet(
            "color: #FFFFFF;"
            "font-size: 13px;"
            "font-weight: bold;"
        );

        layout->addWidget(label);
        layout->addStretch();
        layout->addWidget(value);

        return row;
    }

    void startTest(bool live) {

        if (running)
            return;

        running = true;
        liveMode = live;

        downloadValue->setText("--");
        uploadValue->setText("--");
        pingValue->setText("--");
        jitterValue->setText("--");

        testButton->setEnabled(false);

        liveButton->setText(
            live ? "STOP LIVE TEST" : "LIVE TEST"
        );

        liveButton->setEnabled(live || !running);

        if (!live)
            liveButton->setEnabled(false);

        progress->show();

        statusLabel->setText(
            live
            ? "STARTING LIVE TEST..."
            : "STARTING SPEED TEST..."
        );

        thread = new QThread(this);

        worker = new SpeedWorker(live);

        worker->moveToThread(thread);

        connect(
            thread,
            &QThread::started,
            worker,
            &SpeedWorker::runTest
        );

        connect(
            worker,
            &SpeedWorker::statusChanged,
            this,
            [this](const QString &message) {
                statusLabel->setText(message);
            }
        );

        connect(
            worker,
            &SpeedWorker::testUpdated,
            this,
            [this](
                QString down,
                QString up,
                QString ping,
                QString jitter,
                QString isp,
                QString interface,
                int cycle
            ) {

                downloadValue->setText(down);
                uploadValue->setText(up);
                pingValue->setText(ping);
                jitterValue->setText(jitter);

                ispValue->setText(isp);
                interfaceValue->setText(interface);

                statusLabel->setText(
                    liveMode
                    ? "LIVE TEST - CYCLE " +
                    QString::number(cycle)
                    : "SPEED TEST COMPLETED"
                );
            }
        );

        connect(
            worker,
            &SpeedWorker::workerFinished,
            thread,
            &QThread::quit
        );

        connect(
            thread,
            &QThread::finished,
            worker,
            &QObject::deleteLater
        );

        connect(
            thread,
            &QThread::finished,
            this,
            [this]() {

                progress->hide();

                running = false;

                testButton->setEnabled(true);
                liveButton->setEnabled(true);

                liveButton->setText("LIVE TEST");

                if (liveMode)
                    statusLabel->setText("LIVE TEST STOPPED");
                else
                    statusLabel->setText("SPEED TEST COMPLETED");

                worker = nullptr;

                thread->deleteLater();
                thread = nullptr;
            }
        );

        thread->start();
    }

    void stopTest() {

        if (!running || !worker)
            return;

        statusLabel->setText("STOPPING LIVE TEST...");

        liveButton->setEnabled(false);

        worker->stop();
    }
};

#include "main.moc"

// ======================================
// MAIN
// ======================================

int main(int argc, char *argv[]) {

    QApplication app(argc, argv);

    curl_global_init(CURL_GLOBAL_DEFAULT);

    MainWindow window;

    window.show();

    int result = app.exec();

    curl_global_cleanup();

    return result;
}
