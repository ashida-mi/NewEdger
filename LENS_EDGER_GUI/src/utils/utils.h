#ifndef UTILS_H
#define UTILS_H

#include <functional>

#include <QLayout>
#include <QJsonValue>

#include "../global.h"

void waitForCondition(QObject* parent, std::function<bool()> condition, std::function<void()> onConditionMet, std::function<void()> onMaxWaited,
                      int checkIntervalMs = 500, int maxWaitMs = -1, bool runConditionOnMaxWait = true, const QString& label = "");

// Helper functions

/**
 * Check if a string can be converted to a float.
 *
 * @param value The input string to check.
 * @return True if the string can be converted to a float, false otherwise.
 */
bool is_float(const QString &value);

/**
 * Converts pixels to millimeters.
 *
 * @param pixels The number of pixels.
 * @param dpi The dots per inch (default is 96).
 * @return The equivalent measurement in millimeters.
 */
double pixels_to_mm(double pixels, double dpi = LCD_DPI);

/**
 * Converts millimeters to pixels.
 *
 * @param mm The measurement in millimeters.
 * @param dpi The dots per inch (default is 96).
 * @return The equivalent measurement in pixels.
 */
double mm_to_pixels(double mm, double dpi = LCD_DPI);

/**
 * Converts millimeters to pixels.
 *
 * @param mm The measurement in millimeters.
 * @param dpi The dots per inch (default is 96).
 * @return The equivalent measurement in pixels.
 */
double scaled_mm_to_pixels(double scaled_mm, double dpi = LCD_DPI);

QVector<double> linspace(double start, double end, std::size_t num);

double interp(double x, QVector<double> xp, QVector<double> fp);

QVector<double> translate_interp(QVector<double> pts, double minVal, double maxVal, double newMin, double newMax);

QVector<double> np_interp(const QVector<double> &x, const QVector<double> &xp, const QVector<double> &fp);

/**
 * Interpolates the given list of radii to match the target length (4800).
 * Ensures original values are preserved.
 *
 * @param original_radii List of int radii values.
 * @param target_length The desired length of the output list (default is 4800).
 * @return A new list of interpolated radii with the target length.
 */
QVector<int> interpolate_radii(const QVector<int> &original_radii, int target_length = 4800);

int getSystemVolume();
int getBrightness();

void toggleLayoutVisible(QLayout* layout, bool visible);

QString jsonVal2Str(const QJsonValue& val, const QString& defaultVal);
double jsonVal2Dbl(const QJsonValue& val, double defaultVal);

#endif // UTILS_H
