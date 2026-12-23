// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR BSD-3-Clause
#include <QMatrix4x4>
#include <QVector3D>

namespace src_gui_math3d_qmatrix4x4 {
void wrapper0() {

//! [0]
QMatrix4x4 m;
m.translate(10, 0, 0);
m.rotate(90, 0, 0, 1);
QVector3D result = m.map(QVector3D(1, 0, 0)); // (10, 1, 0)
//! [0]

Q_UNUSED(result);
} // wrapper0


void wrapper1() {

//! [1]
QMatrix4x4 translation;
translation.translate(10, 0, 0);
QMatrix4x4 rotation;
rotation.rotate(90, 0, 0, 1);
QMatrix4x4 m = translation * rotation; // same as m in the previous example
//! [1]

Q_UNUSED(m);
} // wrapper1
} // src_gui_math3d_qmatrix4x4
