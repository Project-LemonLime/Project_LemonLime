/*
 * SPDX-FileCopyrightText: 2011-2018 Project Lemon, Zhipeng Jia
 * SPDX-FileCopyrightText: 2018-2019 Project LemonPlus, Dust1404
 * SPDX-FileCopyrightText: 2019-2022 Project LemonLime
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 */

#include "compilersettings.h"
#include "ui_compilersettings.h"
//
#include "addcompilerwizard.h"
#include "advancedcompilersettingsdialog.h"
#include "base/compiler.h"
#include "base/settings.h"
//
#include <QAction>
#include <QMessageBox>

CompilerSettings::CompilerSettings(QWidget *parent) : QWidget(parent), ui(new Ui::CompilerSettings) {
	ui->setupUi(this);
	ui->sourceExtensions->setValidator(
	    new QRegularExpressionValidator(QRegularExpression("(\\w+;)*\\w+"), this));
	deleteCompilerKeyAction = new QAction(ui->compilerList);
	deleteCompilerKeyAction->setShortcutContext(Qt::WidgetShortcut);
	deleteCompilerKeyAction->setShortcut(QKeySequence::Delete);
	deleteCompilerKeyAction->setEnabled(false);
	ui->compilerList->addAction(deleteCompilerKeyAction);
	connect(ui->moveUpButton, &QToolButton::clicked, this, [this]() { moveCompiler(-1); });
	connect(ui->moveDownButton, &QToolButton::clicked, this, [this]() { moveCompiler(1); });
	connect(ui->addCompilerButton, &QToolButton::clicked, this, &CompilerSettings::addCompiler);
	connect(ui->deleteCompilerButton, &QToolButton::clicked, this, &CompilerSettings::deleteCompiler);
	connect(ui->compilerName, &QLineEdit::textChanged, this, &CompilerSettings::compilerNameChanged);
	connect(ui->sourceExtensions, &QLineEdit::textChanged, this, [this](const QString &text) {
		if (curCompiler)
			curCompiler->setSourceExtensions(text);
	});
	connect(ui->compilerList, &QListWidget::currentRowChanged, this,
	        &CompilerSettings::compilerListCurrentRowChanged);
	connect(ui->advancedButton, &QPushButton::clicked, this, &CompilerSettings::advancedButtonClicked);
	connect(deleteCompilerKeyAction, &QAction::triggered, this, &CompilerSettings::deleteCompiler);
}

CompilerSettings::~CompilerSettings() { delete ui; }

void CompilerSettings::resetEditSettings(Settings *settings) {
	editSettings = settings;
	const QList<Compiler *> &compilerList = editSettings->getCompilerList();
	ui->compilerList->clear();

	for (auto *i : compilerList) {
		ui->compilerList->addItem(i->getCompilerName());
	}

	if (! compilerList.empty()) {
		ui->compilerList->setCurrentRow(0);
		setCurrentCompiler(compilerList[0]);
	} else {
		setCurrentCompiler(nullptr);
	}

	refreshItemState();
}

auto CompilerSettings::checkValid() -> bool {
	const QList<Compiler *> &compilerList = editSettings->getCompilerList();
	QStringList compilerNames;

	for (auto *i : compilerList) {
		compilerNames.append(i->getCompilerName());
	}

	// n^2?
	for (int i = 0; i < compilerList.size(); i++) {
		if (compilerNames.count(compilerNames[i]) > 1) {
			ui->compilerList->setFocus();
			ui->compilerList->setCurrentRow(i);
			const auto text = tr("Compiler %1 appears more than once!").arg(compilerNames[i]);
#if QT_VERSION >= QT_VERSION_CHECK(6, 13, 0)
			QMessageBox::warning(this, tr("Error"), text, Qt::PlainText,
			                     QMessageBox::StandardButtons{QMessageBox::Close});
#else
			QMessageBox box(QMessageBox::Warning, tr("Error"), {}, QMessageBox::Close, this);
			box.setTextFormat(Qt::PlainText);
			box.setText(text);
			box.exec();
#endif
			return false;
		}
	}

	for (int i = 0; i < compilerList.size(); i++) {
		if (compilerList[i]->getCompilerName().isEmpty()) {
			ui->compilerList->setCurrentRow(i);
			ui->compilerName->setFocus();
			QMessageBox::warning(this, tr("Error"), tr("Empty compiler name!"), QMessageBox::Close);
			return false;
		}

		if (compilerList[i]->getSourceExtensions().isEmpty()) {
			ui->compilerList->setCurrentRow(i);
			ui->sourceExtensions->setFocus();
			QMessageBox::warning(this, tr("Error"), tr("Empty source file extensions!"), QMessageBox::Close);
			return false;
		}
	}

	return true;
}

void CompilerSettings::moveCompiler(int delta) {
	int index = ui->compilerList->currentRow();
	int target = index + delta;
	QString curCompilerName = ui->compilerList->currentItem()->text();
	ui->compilerList->currentItem()->setText(ui->compilerList->item(target)->text());
	ui->compilerList->item(target)->setText(curCompilerName);
	editSettings->swapCompiler(target, index);
	ui->compilerList->setCurrentRow(target);
}

void CompilerSettings::addCompiler() {
	AddCompilerWizard wizard(this);
	if (wizard.exec() == QDialog::Accepted) {
		QList<Compiler *> compilerList = editSettings->getCompilerList();
		QStringList compilerNames;

		for (auto &i : compilerList) {
			compilerNames.append(i->getCompilerName());
		}

		compilerList = wizard.getCompilerList();

		for (auto &i : compilerList) {
			if (compilerNames.contains(i->getCompilerName())) {
				int cnt = 2;
				QString name = i->getCompilerName();

				while (compilerNames.contains(QString("%1 (%2)").arg(name).arg(cnt))) {
					cnt++;
				}

				i->setCompilerName(QString("%1 (%2)").arg(name).arg(cnt));
			}

			editSettings->addCompiler(i);
			ui->compilerList->addItem(new QListWidgetItem(i->getCompilerName()));
			ui->compilerList->setCurrentRow(ui->compilerList->count() - 1);
			refreshItemState();
		}
	}
}

void CompilerSettings::deleteCompiler() {
	const auto text = tr("Are you sure to delete compiler %1?").arg(curCompiler->getCompilerName());
#if QT_VERSION >= QT_VERSION_CHECK(6, 13, 0)
	const auto reply = QMessageBox::question(this, tr("LemonLime"), text, Qt::PlainText,
	                                         QMessageBox::Ok | QMessageBox::Cancel);
#else
	QMessageBox box(QMessageBox::Question, tr("LemonLime"), {}, QMessageBox::Ok | QMessageBox::Cancel, this);
	box.setTextFormat(Qt::PlainText);
	box.setText(text);
	const auto reply = box.exec();
#endif
	if (reply == QMessageBox::Cancel) {
		return;
	}

	int index = ui->compilerList->currentRow();
	delete ui->compilerList->item(index);
	editSettings->deleteCompiler(index);
	refreshItemState();
}

void CompilerSettings::setCurrentCompiler(Compiler *compiler) {
	curCompiler = compiler;

	if (! compiler) {
		ui->compilerName->clear();
		ui->sourceExtensions->clear();
		return;
	}

	ui->compilerName->setText(curCompiler->getCompilerName());
	ui->sourceExtensions->setText(curCompiler->getSourceExtensions().join(";"));
}

void CompilerSettings::refreshItemState() {
	const int count = ui->compilerList->count();
	const int row = ui->compilerList->currentRow();
	const bool hasCompilers = count > 0;
	ui->moveUpButton->setEnabled(hasCompilers && row > 0);
	ui->moveDownButton->setEnabled(hasCompilers && row + 1 < count);
	ui->addCompilerButton->setEnabled(true);
	ui->deleteCompilerButton->setEnabled(hasCompilers);
	ui->compilerName->setEnabled(hasCompilers);
	ui->sourceExtensions->setEnabled(hasCompilers);
	ui->compilerNameLabel->setEnabled(hasCompilers);
	ui->sourceExtensionsLabel->setEnabled(hasCompilers);
	ui->advancedButton->setEnabled(hasCompilers);
	deleteCompilerKeyAction->setEnabled(hasCompilers);
}

void CompilerSettings::compilerNameChanged(const QString &text) {
	if (curCompiler) {
		curCompiler->setCompilerName(text);
		ui->compilerList->currentItem()->setText(text);
	}
}

void CompilerSettings::compilerListCurrentRowChanged() {
	if (ui->compilerList->currentItem()) {
		int index = ui->compilerList->currentRow();
		setCurrentCompiler(editSettings->getCompiler(index));
	} else {
		setCurrentCompiler(nullptr);
	}

	refreshItemState();
}

void CompilerSettings::advancedButtonClicked() {
	AdvancedCompilerSettingsDialog dialog(this);
	dialog.resetEditCompiler(curCompiler);
	if (dialog.exec() == QDialog::Accepted)
		curCompiler->copyFrom(dialog.getEditCompiler());
}
