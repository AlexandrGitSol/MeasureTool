#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QGraphicsScene>
#include <QGraphicsPixmapItem>
#include <QDialog>
#include <QVBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QDialogButtonBox>
#include <QDebug>
#include <QToolBar>
#include <QAction>
#include <QDockWidget>
#include <QListWidget>
#include <QMessageBox>
#include <QFileInfo>
#include <QSettings>
#include <QSignalBlocker>
#include <QShortcut>
#include <QAbstractItemView>
#include <QVector>
#include <QFileDialog>
#include <QShowEvent>
#include "Session.h"
#include "GraphicsView.h"
#include "LineItem.h"
#include "PolygonItem.h"
#include "CalibrationItem.h"

class QGraphicsItem;

QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;
}
QT_END_NAMESPACE

class MainWindow : public QMainWindow
{
    QGraphicsScene *scene;

    Q_OBJECT

public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

    void updateView();
    void updateAnnotations();
    void updateListWidget();

private slots:
    void onOpenFile();
    void onSaveFile();
    void onLoadSession();
    void onSaveSession();
    void onSelect();
    void onCalibration();
    void onLine();
    void onCalibrationDone(double ppm);
    void onDeleteLine();
    void onSelectedLine();
    void onSceneSelectionChanged();
    void on_deleteAll_clicked();
    void on_polygonMode_clicked();
    void onMeasurementCreated(const QString& type, double value, const QVector<QPointF>& points);
    void onCalibrationCreated(const QPointF& p1, const QPointF& p2, double realLength);
    void onLineCreated(const QPointF& p1, const QPointF& p2);

    void onPointDragged(QGraphicsItem* owner, int pointIdx, const QPointF& pos);
    void onPointDragFinished();

protected:
    void showEvent(QShowEvent *event) override;

private:
    Session session;
    Ui::MainWindow *ui;
    GraphicsView *graphicsView;
    double currentPixelsPerCm;
    void setupUI();
    void connectSignals();
    void applyCanvasProportions();

    QGraphicsPixmapItem *m_pixmapItem = nullptr;
    CalibrationItem *m_calibItem = nullptr;
    QVector<LineItem*> m_lineItems;
    QVector<PolygonItem*> m_polygonItems;
    bool m_syncing = false;

    QString lastDir() const;
    void saveLastDir(const QString& fullPath);
};
#endif // MAINWINDOW_H
