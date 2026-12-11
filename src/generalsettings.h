/*
 * SPDX-FileCopyrightText: 2011-2018 Project Lemon, Zhipeng Jia
 * SPDX-FileCopyrightText: 2018-2019 Project LemonPlus, Dust1404
 * SPDX-FileCopyrightText: 2019-2022 Project LemonLime
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 */

#pragma once
//

#include <QWidget>

namespace Ui {
	class GeneralSettings;
}

class Settings;

class GeneralSettings : public QWidget {
	Q_OBJECT

  public:
	explicit GeneralSettings(QWidget *parent = nullptr);
	~GeneralSettings();
	void resetEditSettings(Settings *);
	bool checkValid();

  private:
	Ui::GeneralSettings *ui;
	Settings *editSettings{};
};
