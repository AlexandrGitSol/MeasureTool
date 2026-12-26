#include "mainwindow.h"
#include "./ui_mainwindow.h"

QImage cvMatToQImage(const cv::Mat& mat) {
    if (mat.empty()) {
        return QImage();
    }

    // Преобразование для 8-битных изображений
    if (mat.type() == CV_8UC1) {                        // Черно-белое изображение
        return QImage(mat.data, mat.cols, mat.rows, mat.step, QImage::Format_Grayscale8).copy();
    }
    else if (mat.type() == CV_8UC3) {                  // Цветное изображение (BGR)
        cv::Mat rgb;
        cv::cvtColor(mat, rgb, cv::COLOR_BGR2RGB);
        return QImage(rgb.data, rgb.cols, rgb.rows, rgb.step, QImage::Format_RGB888).copy();
    }
    else if (mat.type() == CV_8UC4) {                  // Цветное изображение (BGRA)
        cv::Mat rgba;
        cv::cvtColor(mat, rgba, cv::COLOR_BGRA2RGBA);
        return QImage(rgba.data, rgba.cols, rgba.rows, rgba.step, QImage::Format_RGBA8888).copy();
    }

    return QImage();
}

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
    , scene(nullptr)
    , currentPixelsPerCm(0.0)
{
    ui->setupUi(this);
    setWindowTitle("Measure Tool");
    graphicsView = ui->graphicsView;
    setupUI();
    connectSignals();

    scene = new QGraphicsScene(this);
    ui->graphicsView->setScene(scene);
    ui->graphicsView->setDragMode(QGraphicsView::ScrollHandDrag);
    ui->graphicsView->setTransformationAnchor(QGraphicsView::AnchorUnderMouse);
    ui->graphicsView->setResizeAnchor(QGraphicsView::AnchorUnderMouse);
    ui->graphicsView->setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);

    this->updateView();

    connect(ui->action, &QAction::triggered, this, &MainWindow::onOpenFile);
    connect(ui->action_4, &QAction::triggered, this, &MainWindow::onSaveFile);
    connect(ui->action_3, &QAction::triggered, this, &MainWindow::onSaveSession);
    connect(ui->action_2, &QAction::triggered, this, &MainWindow::onLoadSession);
    connect(ui->pushButton_4, &QPushButton::clicked, this, &MainWindow::onDeleteLine);
    connect(ui->listWidget, &QListWidget::itemSelectionChanged, this, &MainWindow::onSelectedLine);
}

MainWindow::~MainWindow()
{
    delete ui;
}

void MainWindow::updateView(){
    QImage imgout = cvMatToQImage(session.getMat());
    QPixmap pix = QPixmap::fromImage(imgout);
    scene->clear();
    QGraphicsPixmapItem* item = scene->addPixmap(pix);
    scene->setSceneRect(pix.rect());
}

void MainWindow::onOpenFile() {
    QString path = QFileDialog::getOpenFileName(
        this,
        "Открыть изображение",
        lastDir(),                                                     // + стартуем с последней папки
        "Изображения (*.png *.jpg *.jpeg *.bmp);;Все файлы (*)"
        );
    if (path.isEmpty()) return;

    saveLastDir(path);                                                 // + запомнили, где были

    if (!session.loadImage(path)) {
        QMessageBox::warning(this, "Ошибка",
                             "Не удалось загрузить изображение:\n" + path);
        return;
    }
    updateView();
    updateListWidget();
}

void MainWindow::onSaveFile() {
    QString selectedFilter;
    QString startPath = QDir(lastDir()).filePath("result.jpg");        // + предлагаем имя в последней папке
    QString path = QFileDialog::getSaveFileName(
        this,
        "Сохранить изображение",
        startPath,
        "JPEG (*.jpg *.jpeg);;PNG (*.png);;BMP (*.bmp)",
        &selectedFilter
        );
    if (path.isEmpty()) return;

    const QString suffix = QFileInfo(path).suffix().toLower();
    if (suffix != "jpg" && suffix != "jpeg" && suffix != "png" && suffix != "bmp") {
        if (selectedFilter.contains("PNG"))       path += ".png";
        else if (selectedFilter.contains("BMP"))  path += ".bmp";
        else                                      path += ".jpg";
    }

    saveLastDir(path);                                                 // + запомнили папку

    if (!session.saveImage(path)) {
        QMessageBox::warning(this, "Ошибка",
                             "Не удалось сохранить изображение:\n" + path);
        return;
    }
    updateView();
    updateListWidget();
}

void MainWindow::onSaveSession() {
    QString startPath = QDir(lastDir()).filePath("session.json");      // + предлагаем имя в последней папке
    QString path = QFileDialog::getSaveFileName(
        this,
        "Сохранить сессию",
        startPath,
        "JSON (*.json);;Все файлы (*)"
        );
    if (path.isEmpty()) return;

    if (QFileInfo(path).suffix().toLower() != "json")
        path += ".json";

    saveLastDir(path);                                                 // + запомнили папку

    if (!session.saveSession(path)) {
        QMessageBox::warning(this, "Ошибка",
                             "Не удалось сохранить сессию:\n" + path);
    }
}

void MainWindow::onLoadSession() {
    QString path = QFileDialog::getOpenFileName(
        this,
        "Загрузить сессию",
        lastDir(),                                                     // + стартуем с последней папки
        "JSON (*.json);;Все файлы (*)"
        );
    if (path.isEmpty()) return;

    saveLastDir(path);                                                 // + запомнили, где были

    if (!session.loadSession(path)) {
        QMessageBox::warning(this, "Ошибка",
                             "Не удалось загрузить сессию.\n"
                             "Проверьте, что JSON корректен, а изображение по пути из него доступно.");
        return;
    }
    updateView();
    updateListWidget();
}

QString MainWindow::lastDir() const {
    QSettings settings;
    return settings.value("paths/lastDir", QDir::homePath()).toString();
}

void MainWindow::saveLastDir(const QString& fullPath) {
    if (fullPath.isEmpty()) return;
    QSettings settings;
    settings.setValue("paths/lastDir", QFileInfo(fullPath).absolutePath());
}

void MainWindow::setupUI()
{
    connect(ui->pushButton, &QPushButton::clicked, this, &MainWindow::onPan);
    connect(ui->pushButton_2, &QPushButton::clicked, this, &MainWindow::onCalibration);
    connect(ui->pushButton_3, &QPushButton::clicked, this, &MainWindow::onLine);
}

void MainWindow::connectSignals()
{
    connect(graphicsView, &GraphicsView::calibrationDone,
            this, &MainWindow::onCalibrationDone);
    connect(graphicsView, &GraphicsView::measurementCreated,
            this, &MainWindow::onMeasurementCreated);
    connect(graphicsView, &GraphicsView::calibrationCreated,
            this, &MainWindow::onCalibrationCreated);
    connect(graphicsView, &GraphicsView::lineCreated,
            this, &MainWindow::onLineCreated);
}

void MainWindow::onPan() { graphicsView->setMode(GraphicsView::Pan); }
void MainWindow::onCalibration() { graphicsView->setMode(GraphicsView::Calibration); }
void MainWindow::onLine() { graphicsView->setMode(GraphicsView::Line); }

void MainWindow::onCalibrationDone(double ppm)
{
    currentPixelsPerCm = ppm;
    statusBar()->showMessage(QString("Калибровка: %1 пикс/см").arg(ppm));
}

void MainWindow::onDeleteLine(){
    QListWidgetItem *item = ui->listWidget->selectedItems().value(0);
    if (!item) return;
    int row = ui->listWidget->row(item);

    session.delObject(row);

    updateListWidget();
    updateView();
}

void MainWindow::onSelectedLine(){
    QListWidgetItem *item = ui->listWidget->selectedItems().value(0);
    int row = item ? ui->listWidget->row(item) : -1;
    session.selectedObject(row);
    session.renderImage();
    this->updateView();
}

void MainWindow::updateListWidget(){
    QSignalBlocker blocker(ui->listWidget);
    ui->listWidget->clear();
    std::vector<QString> all = session.getObjects();
    for (const auto& l : all){
        ui->listWidget->addItem(l);
    }
}

void MainWindow::on_deleteAll_clicked()
{
    session.delAllObjects();
    updateListWidget();
    updateView();
}

void MainWindow::on_polygonMode_clicked()
{
    graphicsView->setMode(GraphicsView::Polygon);
}

void MainWindow::onMeasurementCreated(const QString& type, double value,
                                      const QVector<QPointF>& points)
{
    if (type == "Polygon") {
        session.addPolygon(points);   // value (пиксельная площадь) не нужен — Session считает сам
        session.renderImage();
        updateView();
        updateListWidget();
    }
}

void MainWindow::onCalibrationCreated(const QPointF& p1, const QPointF& p2, double realLength)
{
    session.addCalibration(p1, p2, realLength);
    session.renderImage();
    updateView();
    updateListWidget();
}

void MainWindow::onLineCreated(const QPointF& p1, const QPointF& p2)
{
    session.addLine(p1, p2);
    session.renderImage();
    updateView();
    updateListWidget();
}
