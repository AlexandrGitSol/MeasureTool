#ifndef SESSION_H
#define SESSION_H

#include <QString>
#include <QVector>
#include <QList>
#include <QDir>
#include <vector>
#include <opencv2/opencv.hpp>
#include <QPoint>
#include <fstream>
#include <iomanip>
#include <cmath>
#include <sstream>
#include <QFileInfo>
#include "../libs/json.hpp"
#include "Line.h"
#include "Polygon.h"
#include "Calibration.h"

struct SessionState {
    std::vector<Line> lines;
    std::vector<Polygon> polygons;
    Calibration calibration;

    bool operator==(const SessionState& other) const;
    bool operator!=(const SessionState& other) const { return !(*this == other); }
};

class Session{
    cv::Mat orig_img;
    QString path_to_img;
    std::vector<Line> lines;
    Calibration calibration;
    std::vector<Polygon> polygons;

public:
    Session();
    Session(const QString& path_);
    bool loadImage(const QString& fullPath);
    bool loadSession(const QString& fullPath);
    bool saveSession(const QString& fullPath) const;
    void addLine(QPointF p1q, QPointF p2q);
    void addCalibration(QPointF p1q, QPointF p2q, double rl);
    void addPolygon(const QVector<QPointF>& points);
    void delObjects(const QList<int>& indices);
    void delAllObjects();
    std::vector<QString> getObjects() const;
    cv::Mat getOrigMat() const;

    // Снимок/восстановление для undo/redo
    SessionState snapshot() const;
    void restoreState(const SessionState& state);

    // Редактирование вершин
    void moveCalibrationPoint(int pointIdx, QPointF pos);
    void moveLinePoint(int lineIdx, int pointIdx, QPointF pos);
    void movePolygonPoint(int polyIdx, int pointIdx, QPointF pos);

    const std::vector<Line>& getLines() const { return lines; }
    const std::vector<Polygon>& getPolygons() const { return polygons; }
    const Calibration& getCalibration() const { return calibration; }

    double pixelsPerCm() const;
    double lineLengthCm(const Line& l) const;
    double polygonAreaCm2(const Polygon& p) const;
};

#endif // SESSION_H
