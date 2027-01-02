#include "mainwindow.h"
#include "./ui_mainwindow.h"
#include <QTimer>
#include <QUndoStack>
#include <QUndoCommand>
#include <QMenuBar>
#include <QMenu>

QImage cvMatToQImage(const cv::Mat& mat) {
    if (mat.empty()) return QImage();
    if (mat.type() == CV_8UC1) {
        return QImage(mat.data, mat.cols, mat.rows, mat.step, QImage::Format_Grayscale8).copy();
    }
    else if (mat.type() == CV_8UC3) {
        cv::Mat rgb;
        cv::cvtColor(mat, rgb, cv::COLOR_BGR2RGB);
        return QImage(rgb.data, rgb.cols, rgb.rows, rgb.step, QImage::Format_RGB888).copy();
    }
    else if (mat.type() == CV_8UC4) {
        cv::Mat rgba;
        cv::cvtColor(mat, rgba, cv::COLOR_BGRA2RGBA);
        return QImage(rgba.data, rgba.cols, rgba.rows, rgba.step, QImage::Format_RGBA8888).copy();
    }
    return QImage();
}

class SessionSnapshotCommand : public QUndoCommand
{
public:
    SessionSnapshotCommand(Session* session,
                           const SessionState& before,
                           const SessionState& after,
                           const QString& text)
        : QUndoCommand(text)
        , m_session(session)
        , m_before(before)
        , m_after(after)
    {}

    void undo() override { m_session->restoreState(m_before); }
    void redo() override { m_session->restoreState(m_after); }

private:
    Session* m_session;
    SessionState m_before;
    SessionState m_after;
};

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
    , scene(nullptr)
    , currentPixelsPerCm(0.0)
{
    ui->setupUi(this);
    setWindowTitle("Measure Tool");
    graphicsView = ui->graphicsView;
    m_undoStack = new QUndoStack(this);

    setupUI();
    setupMenus();
    connectSignals();

    scene = new QGraphicsScene(this);
    ui->graphicsView->setScene(scene);
    ui->graphicsView->setTransformationAnchor(QGraphicsView::AnchorUnderMouse);
    ui->graphicsView->setResizeAnchor(QGraphicsView::AnchorUnderMouse);
    ui->graphicsView->setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);

    m_pixmapItem = scene->addPixmap(QPixmap());
    m_pixmapItem->setZValue(0);

    connect(ui->pushButton_4, &QPushButton::clicked, this, &MainWindow::onDeleteLine);
    connect(ui->listWidget, &QListWidget::itemSelectionChanged, this, &MainWindow::onSelectedLine);
    connect(scene, &QGraphicsScene::selectionChanged, this, &MainWindow::onSceneSelectionChanged);

    ui->listWidget->setSelectionMode(QAbstractItemView::ExtendedSelection);

    connect(m_undoStack, &QUndoStack::indexChanged, this, [this](int){
        updateAnnotations();
        updateListWidget();
    });

    this->updateView();
    applyCanvasProportions();
}

MainWindow::~MainWindow()
{
    delete ui;
}

void MainWindow::showEvent(QShowEvent *event)
{
    QMainWindow::showEvent(event);
    QTimer::singleShot(0, this, [this]{ applyCanvasProportions(); });
}

void MainWindow::applyCanvasProportions()
{
    if (!ui->splitter) return;

    const int total = ui->splitter->width();
    if (total <= 0) return;

    const int minCanvas = total * 2 / 3;
    const int currentCanvas = ui->graphicsView->width();

    if (currentCanvas >= minCanvas) return;

    ui->splitter->setSizes({minCanvas, total - minCanvas});
}

void MainWindow::setupMenus()
{
    QMenuBar *mb = menuBar();

    // === Файл ===
    QMenu *fileMenu = mb->addMenu("Файл");
    {
        QAction *actOpen = fileMenu->addAction("Открыть…");
        actOpen->setShortcut(QKeySequence("Ctrl+O"));
        connect(actOpen, &QAction::triggered, this, &MainWindow::onOpenFile);

        QAction *actSaveImg = fileMenu->addAction("Сохранить изображение");
        connect(actSaveImg, &QAction::triggered, this, &MainWindow::onSaveFile);

        QAction *actSaveSession = fileMenu->addAction("Сохранить сессию");
        connect(actSaveSession, &QAction::triggered, this, &MainWindow::onSaveSession);

        QAction *actLoadSession = fileMenu->addAction("Загрузить сессию");
        connect(actLoadSession, &QAction::triggered, this, &MainWindow::onLoadSession);
    }

    // === Правка ===
    QMenu *editMenu = mb->addMenu("Правка");
    {
        m_undoAction = editMenu->addAction("Отменить");
        m_undoAction->setShortcut(QKeySequence("Ctrl+Z"));
        m_undoAction->setEnabled(false);
        connect(m_undoAction, &QAction::triggered, m_undoStack, &QUndoStack::undo);
        connect(m_undoStack, &QUndoStack::canUndoChanged, m_undoAction, &QAction::setEnabled);

        m_redoAction = editMenu->addAction("Повторить");
        m_redoAction->setShortcuts({QKeySequence("Ctrl+Y"), QKeySequence("Ctrl+Shift+Z")});
        m_redoAction->setEnabled(false);
        connect(m_redoAction, &QAction::triggered, m_undoStack, &QUndoStack::redo);
        connect(m_undoStack, &QUndoStack::canRedoChanged, m_redoAction, &QAction::setEnabled);

        editMenu->addSeparator();

        QAction *actDelete = editMenu->addAction("Удалить");
        actDelete->setShortcut(QKeySequence::Delete);
        connect(actDelete, &QAction::triggered, this, &MainWindow::onDeleteLine);

        QAction *actDeleteAll = editMenu->addAction("Удалить всё");
        connect(actDeleteAll, &QAction::triggered, this, &MainWindow::on_deleteAll_clicked);

        editMenu->addSeparator();

        QAction *actSelectAll = editMenu->addAction("Выделить всё");
        actSelectAll->setShortcut(QKeySequence("Ctrl+A"));
        connect(actSelectAll, &QAction::triggered, this, &MainWindow::onSelectAll);
    }

    // === Вид ===
    QMenu *viewMenu = mb->addMenu("Вид");
    {
        m_objectsPanelAction = viewMenu->addAction("Панель объектов");
        m_objectsPanelAction->setCheckable(true);
        m_objectsPanelAction->setChecked(true);
        connect(m_objectsPanelAction, &QAction::toggled, this, &MainWindow::onToggleObjectsPanel);
    }
}

void MainWindow::pushSnapshot(const SessionState& before, const QString& text)
{
    SessionState after = session.snapshot();
    if (before == after) return;
    m_undoStack->push(new SessionSnapshotCommand(&session, before, after, text));
}

void MainWindow::updateView(){
    cv::Mat orig = session.getOrigMat();
    if (!orig.empty()) {
        QImage img = cvMatToQImage(orig);
        QPixmap pix = QPixmap::fromImage(img);
        m_pixmapItem->setPixmap(pix);
        scene->setSceneRect(QRectF(0, 0, pix.width(), pix.height()));
    } else {
        m_pixmapItem->setPixmap(QPixmap());
        scene->setSceneRect(QRectF(0, 0, 0, 0));
    }
    updateAnnotations();
}

void MainWindow::updateAnnotations()
{
    bool prev = m_syncing;
    m_syncing = true;

    const Calibration &cal = session.getCalibration();
    if (cal.realLength > 0) {
        if (!m_calibItem) {
            m_calibItem = new CalibrationItem();
            scene->addItem(m_calibItem);
            m_calibItem->setZValue(1);
        }
        m_calibItem->setLineData(QPointF(cal.p1.x, cal.p1.y), QPointF(cal.p2.x, cal.p2.y));
        m_calibItem->setLabelText(QString("%1 cm").arg(cal.realLength, 0, 'f', 2));
    } else if (m_calibItem) {
        scene->removeItem(m_calibItem);
        delete m_calibItem;
        m_calibItem = nullptr;
    }

    const auto &lines = session.getLines();
    while (m_lineItems.size() > (int)lines.size()) {
        auto *it = m_lineItems.takeLast();
        scene->removeItem(it);
        delete it;
    }
    while (m_lineItems.size() < (int)lines.size()) {
        auto *it = new LineItem(m_lineItems.size());
        scene->addItem(it);
        it->setZValue(1);
        m_lineItems.append(it);
    }
    double ppm = session.pixelsPerCm();
    for (int i = 0; i < (int)lines.size(); ++i) {
        m_lineItems[i]->setIndex(i);
        m_lineItems[i]->setLineData(QPointF(lines[i].p1.x, lines[i].p1.y),
                                    QPointF(lines[i].p2.x, lines[i].p2.y));
        if (ppm <= 0)
            m_lineItems[i]->setLabelText("—");
        else
            m_lineItems[i]->setLabelText(QString("%1 cm").arg(session.lineLengthCm(lines[i]), 0, 'f', 2));
    }

    const auto &polys = session.getPolygons();
    while (m_polygonItems.size() > (int)polys.size()) {
        auto *it = m_polygonItems.takeLast();
        scene->removeItem(it);
        delete it;
    }
    while (m_polygonItems.size() < (int)polys.size()) {
        auto *it = new PolygonItem(m_polygonItems.size());
        scene->addItem(it);
        it->setZValue(1);
        m_polygonItems.append(it);
    }
    for (int i = 0; i < (int)polys.size(); ++i) {
        m_polygonItems[i]->setIndex(i);
        QPolygonF poly;
        for (const auto &pt : polys[i].points)
            poly << QPointF(pt.x, pt.y);
        m_polygonItems[i]->setPolygonData(poly);
        if (ppm <= 0)
            m_polygonItems[i]->setLabelText("—");
        else
            m_polygonItems[i]->setLabelText(QString("%1 cm²").arg(session.polygonAreaCm2(polys[i]), 0, 'f', 2));
    }

    m_syncing = prev;
}

void MainWindow::onOpenFile() {
    QString path = QFileDialog::getOpenFileName(
        this, "Открыть изображение", lastDir(),
        "Изображения (*.png *.jpg *.jpeg *.bmp);;Все файлы (*)"
        );
    if (path.isEmpty()) return;

    saveLastDir(path);

    if (!session.loadImage(path)) {
        QMessageBox::warning(this, "Ошибка",
                             "Не удалось загрузить изображение:\n" + path);
        return;
    }
    m_undoStack->clear();
    graphicsView->setMode(GraphicsView::Select);
    updateView();
    updateListWidget();
    applyCanvasProportions();
}

void MainWindow::onSaveFile() {
    if (session.getOrigMat().empty()) {
        QMessageBox::warning(this, "Ошибка", "Нет изображения для сохранения.");
        return;
    }

    QString selectedFilter;
    QString startPath = QDir(lastDir()).filePath("result.jpg");
    QString path = QFileDialog::getSaveFileName(
        this, "Сохранить изображение", startPath,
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

    saveLastDir(path);

    int w = session.getOrigMat().cols;
    int h = session.getOrigMat().rows;
    QImage out(w, h, QImage::Format_RGB888);
    out.fill(Qt::white);
    QPainter p(&out);
    p.setRenderHint(QPainter::Antialiasing, true);
    scene->render(&p, QRectF(0, 0, w, h), scene->sceneRect());
    p.end();

    if (!out.save(path)) {
        QMessageBox::warning(this, "Ошибка",
                             "Не удалось сохранить изображение:\n" + path);
    }
}

void MainWindow::onSaveSession() {
    QString startPath = QDir(lastDir()).filePath("session.json");
    QString path = QFileDialog::getSaveFileName(
        this, "Сохранить сессию", startPath,
        "JSON (*.json);;Все файлы (*)"
        );
    if (path.isEmpty()) return;

    if (QFileInfo(path).suffix().toLower() != "json")
        path += ".json";

    saveLastDir(path);

    if (!session.saveSession(path)) {
        QMessageBox::warning(this, "Ошибка",
                             "Не удалось сохранить сессию:\n" + path);
    }
}

void MainWindow::onLoadSession() {
    QString path = QFileDialog::getOpenFileName(
        this, "Загрузить сессию", lastDir(),
        "JSON (*.json);;Все файлы (*)"
        );
    if (path.isEmpty()) return;

    saveLastDir(path);

    if (!session.loadSession(path)) {
        QMessageBox::warning(this, "Ошибка",
                             "Не удалось загрузить сессию.\n"
                             "Проверьте, что JSON корректен, а изображение по пути из него доступно.");
        return;
    }
    m_undoStack->clear();
    graphicsView->setMode(GraphicsView::Select);
    updateView();
    updateListWidget();
    applyCanvasProportions();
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
    connect(ui->pushButton, &QPushButton::clicked, this, &MainWindow::onSelect);
    connect(ui->pushButton_2, &QPushButton::clicked, this, &MainWindow::onCalibration);
    connect(ui->pushButton_3, &QPushButton::clicked, this, &MainWindow::onLine);

    if (ui->splitter) {
        ui->splitter->setStretchFactor(0, 2);
        ui->splitter->setStretchFactor(1, 1);
    }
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
    connect(graphicsView, &GraphicsView::pointDragStarted,
            this, &MainWindow::onPointDragStarted);
    connect(graphicsView, &GraphicsView::pointDragged,
            this, &MainWindow::onPointDragged);
    connect(graphicsView, &GraphicsView::pointDragFinished,
            this, &MainWindow::onPointDragFinished);
}

void MainWindow::onSelect() { graphicsView->setMode(GraphicsView::Select); }
void MainWindow::onCalibration() { graphicsView->setMode(GraphicsView::Calibration); }
void MainWindow::onLine() { graphicsView->setMode(GraphicsView::Line); }

void MainWindow::onCalibrationDone(double ppm)
{
    currentPixelsPerCm = ppm;
    statusBar()->showMessage(QString("Калибровка: %1 пикс/см").arg(ppm));
}

void MainWindow::onDeleteLine(){
    QList<int> indices;
    int baseLine = 1;
    int basePoly = baseLine + (int)session.getLines().size();

    for (QGraphicsItem *item : scene->selectedItems()) {
        QString kind = item->data(0).toString();
        int idx = item->data(1).toInt();
        if (kind == "calibration") indices.append(0);
        else if (kind == "line") indices.append(baseLine + idx);
        else if (kind == "polygon") indices.append(basePoly + idx);
    }

    for (QListWidgetItem *it : ui->listWidget->selectedItems()) {
        int row = ui->listWidget->row(it);
        if (!indices.contains(row))
            indices.append(row);
    }

    if (indices.isEmpty()) return;

    SessionState before = session.snapshot();
    session.delObjects(indices);
    pushSnapshot(before, "Удалить");
}

void MainWindow::onSelectedLine(){
    if (m_syncing) return;
    m_syncing = true;

    QList<int> rows;
    for (QListWidgetItem *it : ui->listWidget->selectedItems())
        rows.append(ui->listWidget->row(it));

    scene->clearSelection();

    int nLines = (int)session.getLines().size();
    int nPolys = (int)session.getPolygons().size();
    int baseLine = 1;
    int basePoly = baseLine + nLines;

    for (int row : rows) {
        if (row == 0 && m_calibItem) {
            m_calibItem->setSelected(true);
        } else if (row >= baseLine && row < basePoly) {
            int idx = row - baseLine;
            if (idx >= 0 && idx < m_lineItems.size())
                m_lineItems[idx]->setSelected(true);
        } else if (row >= basePoly && row < basePoly + nPolys) {
            int idx = row - basePoly;
            if (idx >= 0 && idx < m_polygonItems.size())
                m_polygonItems[idx]->setSelected(true);
        }
    }

    m_syncing = false;
}

void MainWindow::onSceneSelectionChanged(){
    if (m_syncing) return;
    m_syncing = true;

    QListWidget *lw = ui->listWidget;
    QSignalBlocker blocker(lw);
    lw->clearSelection();

    int nLines = (int)session.getLines().size();
    int baseLine = 1;
    int basePoly = baseLine + nLines;

    for (QGraphicsItem *item : scene->selectedItems()) {
        QString kind = item->data(0).toString();
        int idx = item->data(1).toInt();
        int listRow = -1;
        if (kind == "calibration") listRow = 0;
        else if (kind == "line") listRow = baseLine + idx;
        else if (kind == "polygon") listRow = basePoly + idx;

        if (listRow >= 0 && listRow < lw->count())
            lw->item(listRow)->setSelected(true);
    }

    m_syncing = false;
}

void MainWindow::updateListWidget(){
    QSignalBlocker blocker(ui->listWidget);

    QList<int> selectedRows;
    for (QListWidgetItem *it : ui->listWidget->selectedItems())
        selectedRows.append(ui->listWidget->row(it));

    ui->listWidget->clear();
    std::vector<QString> all = session.getObjects();
    for (int i = 0; i < (int)all.size(); ++i) {
        ui->listWidget->addItem(all[i]);
        if (selectedRows.contains(i))
            ui->listWidget->item(i)->setSelected(true);
    }
}

void MainWindow::on_deleteAll_clicked()
{
    SessionState before = session.snapshot();
    session.delAllObjects();
    pushSnapshot(before, "Удалить всё");
}

void MainWindow::on_polygonMode_clicked()
{
    graphicsView->setMode(GraphicsView::Polygon);
}

void MainWindow::onMeasurementCreated(const QString& type, double value,
                                      const QVector<QPointF>& points)
{
    if (type == "Polygon") {
        SessionState before = session.snapshot();
        session.addPolygon(points);
        pushSnapshot(before, "Полигон");
    }
}

void MainWindow::onCalibrationCreated(const QPointF& p1, const QPointF& p2, double realLength)
{
    SessionState before = session.snapshot();
    session.addCalibration(p1, p2, realLength);
    pushSnapshot(before, "Калибровка");
}

void MainWindow::onLineCreated(const QPointF& p1, const QPointF& p2)
{
    SessionState before = session.snapshot();
    session.addLine(p1, p2);
    pushSnapshot(before, "Линия");
}

void MainWindow::onPointDragStarted(QGraphicsItem*, int)
{
    m_dragSnapshotBefore = session.snapshot();
    m_dragHasSnapshot = true;
}

void MainWindow::onPointDragged(QGraphicsItem* owner, int pointIdx, const QPointF& pos)
{
    if (!owner) return;
    const QString kind = owner->data(0).toString();
    const int idx = owner->data(1).toInt();

    if (kind == "calibration") {
        session.moveCalibrationPoint(pointIdx, pos);
    } else if (kind == "line") {
        session.moveLinePoint(idx, pointIdx, pos);
    } else if (kind == "polygon") {
        session.movePolygonPoint(idx, pointIdx, pos);
    }
    updateAnnotations();
}

void MainWindow::onPointDragFinished()
{
    if (m_dragHasSnapshot) {
        m_dragHasSnapshot = false;
        pushSnapshot(m_dragSnapshotBefore, "Перемещение точки");
    }
}

void MainWindow::onSelectAll()
{
    if (!scene) return;
    for (QGraphicsItem* item : scene->items()) {
        if (item->flags() & QGraphicsItem::ItemIsSelectable)
            item->setSelected(true);
    }
}

void MainWindow::onToggleObjectsPanel(bool visible)
{
    ui->groupBox->setVisible(visible);
}
