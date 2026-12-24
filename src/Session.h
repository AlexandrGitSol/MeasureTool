#ifndef SESSION_H
#define SESSION_H

#include <QString>
#include <QVector>
#include <QDir>
#include <QFileDialog>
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

class Session{
    cv::Mat img;
    cv::Mat orig_img;
    QString path_to_img;
    std::vector<Line> lines;
    Calibration calibration;
    std::vector<Polygon> polygons;
    int selectedobject = -1;

public:
    Session();
    Session(const QString& path_);
    bool loadImage(const QString& fullPath);
    bool saveImage(const QString& fullPath);
    bool loadSession(const QString& fullPath);
    bool saveSession(const QString& fullPath) const;
    void addLine(QPointF p1q, QPointF p2q);
    void addCalibration(QPointF p1q, QPointF p2q, double rl);
    void renderImage();
    void delObject(int ind);
    void delAllObjects();
    void addPolygon(const QVector<QPointF>& points);
    void selectedObject(int ind);
    std::vector<QString> getObjects() const;
    cv::Mat getMat() const;

    double pixelsPerCm() const;
    double lineLengthCm(const Line& l) const;
    double polygonAreaCm2(const Polygon& p) const;
};


#endif // SESSION_H
