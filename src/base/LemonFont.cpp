/*
 * SPDX-FileCopyrightText: 2026 Project LemonLime
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 */

#include "base/LemonFont.hpp"

#include <QApplication>
#include <QFontDatabase>

namespace Lemon::UiFont {
	QFont defaultFont() {
		QFont font = QFontDatabase::systemFont(QFontDatabase::GeneralFont);
#ifdef Q_OS_WIN
		font.setFamily(QStringLiteral("Microsoft YaHei"));
		font.setHintingPreference(QFont::PreferNoHinting);
#endif
		font.setPointSize(BodyPointSize);
		return font;
	}

	QString roleStyleSheet() {
		return QStringLiteral(R"(QLabel[role="title"] { font-size: %1pt; font-weight: bold; })")
		    .arg(TitlePointSize);
	}

	void initialize(QApplication &app) {
		// Installing the first style sheet reloads the platform fonts for menus and item views.
		app.setStyleSheet(roleStyleSheet());
		app.setFont(defaultFont());
	}
} // namespace Lemon::UiFont
