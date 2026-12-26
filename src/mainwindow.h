#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QGraphicsScene>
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
#include "Session.h"
#include "GraphicsView.h"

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
    void updateListWidget();

private slots:
    void onOpenFile();
    void onSaveFile();
    void onLoadSession();
    void onSaveSession();
    void onPan();
    void onCalibration();
    void onLine();
    void onCalibrationDone(double ppm);
    void onDeleteLine();
    void onSelectedLine();
    void on_deleteAll_clicked();
    void on_polygonMode_clicked();
    void onMeasurementCreated(const QString& type, double value, const QVector<QPointF>& points);

    void onCalibrationCreated(const QPointF& p1, const QPointF& p2, double realLength);
    void onLineCreated(const QPointF& p1, const QPointF& p2);

private:
    Session session;
    Ui::MainWindow *ui;
    GraphicsView *graphicsView;
    double currentPixelsPerCm;
    void setupUI();
    void connectSignals();

    // + хелперы для запоминания последней папки
    QString lastDir() const;
    void saveLastDir(const QString& fullPath);
};
#endif // MAINWINDOW_H
