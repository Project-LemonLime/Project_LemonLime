/*
 * SPDX-FileCopyrightText: 2026 Project LemonLime
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 */

#pragma once

#include <QFont>
#include <QString>

class QApplication;

namespace Lemon::UiFont {
	inline constexpr int BodyPointSize = 10;
	inline constexpr int TitlePointSize = 14;

	QFont defaultFont();
	QString roleStyleSheet();
	void initialize(QApplication &app);
} // namespace Lemon::UiFont