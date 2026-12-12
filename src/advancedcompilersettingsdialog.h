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

#include <QDialog>

class Compiler;
class QLineEdit;

namespace Ui {
	class AdvancedCompilerSettingsDialog;
}

class AdvancedCompilerSettingsDialog : public QDialog {
	Q_OBJECT

  public:
	explicit AdvancedCompilerSettingsDialog(QWidget *parent = nullptr);
	~AdvancedCompilerSettingsDialog();
	QSize sizeHint() const override;
	void resetEditCompiler(Compiler *);
	Compiler *getEditCompiler() const;
	void accept() override;

  private:
	Ui::AdvancedCompilerSettingsDialog *ui;
	Compiler *editCompiler;
	int configCount{};
	void selectExecutablePath(QLineEdit *, const QString &);

  private slots:
	void compilerTypeChanged();
	void configurationIndexChanged();
	void configurationTextChanged();
	void deleteConfiguration();
	void environmentVariablesButtonClicked();
};
