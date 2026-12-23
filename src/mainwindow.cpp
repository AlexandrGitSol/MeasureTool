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
    // Получаем указатель на продвинутый GraphicsView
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
    connect(ui->listWidget, &QListWidget::currentItemChanged, this, &MainWindow::onSelectedLine);
}

MainWindow::~MainWindow()
{
    delete ui;
}

void MainWindow::updateView(){
    QImage imgout = cvMatToQImage(session.getMat()); // 3. Конвертировать в QImage
    QPixmap pix = QPixmap::fromImage(imgout);        // 4. Конвертировать в QPixmap
    scene->clear();
    QGraphicsPixmapItem* item = scene->addPixmap(pix); // 5. Добавить на сцену (сразу возвращает указатель)
    scene->setSceneRect(pix.rect());
}

void MainWindow::onOpenFile() {
    QDialog dialog(this);
    dialog.setWindowTitle("Открыть");

    QVBoxLayout layout(&dialog);
    QLabel label("Введите путь к фото:");
    QLineEdit edit;
    QDialogButtonBox buttons(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);

    layout.addWidget(&label);
    layout.addWidget(&edit);
    layout.addWidget(&buttons);

    connect(&buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(&buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

    if (dialog.exec() == QDialog::Accepted) {
        if (!session.loadImage(edit.text())) {
            QMessageBox::warning(this, "Ошибка", "Не удалось загрузить изображение:\n" + edit.text());
        }
        updateView();
        updateListWidget();
    }
}

void MainWindow::onSaveFile() {
    QDialog dialog(this);
    dialog.setWindowTitle("Сохранить");

    QVBoxLayout layout(&dialog);
    QLabel label1("Введите путь к папке:");
    QLineEdit edit1;
    QLabel label2("Введите имя файла:");
    QLineEdit edit2;
    QDialogButtonBox buttons(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);

    layout.addWidget(&label1);
    layout.addWidget(&edit1);
    layout.addWidget(&label2);
    layout.addWidget(&edit2);
    layout.addWidget(&buttons);

    connect(&buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(&buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

    if (dialog.exec() == QDialog::Accepted) {
        if (!session.saveImage(edit1.text(), edit2.text())) {
            QMessageBox::warning(this, "Ошибка", "Не удалось сохранить изображение.");
        }
        updateView();
        updateListWidget();
    }
}

void MainWindow::onSaveSession() {
    QDialog dialog(this);
    dialog.setWindowTitle("Сохранить сессию");

    QVBoxLayout layout(&dialog);
    QLabel label1("Введите путь к папке:");
    QLineEdit edit1;
    QLabel label2("Введите имя сессии:");
    QLineEdit edit2;
    QDialogButtonBox buttons(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);

    layout.addWidget(&label1);
    layout.addWidget(&edit1);
    layout.addWidget(&label2);
    layout.addWidget(&edit2);
    layout.addWidget(&buttons);

    connect(&buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(&buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

    if (dialog.exec() == QDialog::Accepted) {
        if (!session.saveSession(edit1.text(), edit2.text())) {
            QMessageBox::warning(this, "Ошибка", "Не удалось сохранить сессию.");
        }
    }
}

void MainWindow::onLoadSession() {
    QDialog dialog(this);
    dialog.setWindowTitle("Загрузить сессию");

    QVBoxLayout layout(&dialog);
    QLabel label("Введите путь к сессии:");
    QLineEdit edit;
    QDialogButtonBox buttons(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);

    layout.addWidget(&label);
    layout.addWidget(&edit);
    layout.addWidget(&buttons);

    connect(&buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(&buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

    if (dialog.exec() == QDialog::Accepted) {
        if (session.loadSession(edit.text())) {
            updateView();
            updateListWidget();
        } else {
            QMessageBox::warning(this, "Ошибка",
                                 "Не удалось загрузить сессию.\nПроверьте путь к JSON-файлу и наличие изображения.");
        }
    }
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
    QModelIndex index = ui->listWidget->currentIndex();
    int row = index.row();

    if (row != -1){
        session.delObject(row);
    }

    updateListWidget();
    updateView();

}

void MainWindow::onSelectedLine(){
    session.selectedObject(ui->listWidget->currentRow());
    session.renderImage();
    this->updateView();
}

void MainWindow::updateListWidget(){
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
