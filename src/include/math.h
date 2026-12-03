/* IC-705 DOOM -- Modified firmware by SP8RPA
 * Copyright (C) 2026 SP8RPA
 * SPDX-License-Identifier: GPL-3.0-or-later, with an additional term under section 7(b):
 * see LICENSE and ADDITIONAL_TERMS.md in the repository root. */
#ifndef _IC_MATH_H
#define _IC_MATH_H
double sin(double x);
double cos(double x);
double fabs(double x);
double sqrt(double x);
double floor(double x);
double ceil(double x);
double pow(double a, double b);
double log(double x);
double log10(double x);
double exp(double x);
double atan2(double y, double x);
float sinf(float x);
float cosf(float x);
#define M_PI 3.14159265358979323846
#endif
