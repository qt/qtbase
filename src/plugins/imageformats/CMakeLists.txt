# Copyright (C) 2022 The Qt Company Ltd.
# SPDX-License-Identifier: BSD-3-Clause

if(QT_FEATURE_ico)
    add_subdirectory(ico)
endif()
if(QT_FEATURE_imageformat_jpeg)
    add_subdirectory(jpeg)
endif()
if(QT_FEATURE_gif)
    add_subdirectory(gif)
endif()
