/*
 * SPDX-FileCopyrightText: 2011-2018 Project Lemon, Zhipeng Jia
 * SPDX-FileCopyrightText: 2018-2019 Project LemonPlus, Dust1404
 * SPDX-FileCopyrightText: 2019-2022 Project LemonLime
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 */

#include "advancedcompilersettingsdialog.h"
#include "ui_advancedcompilersettingsdialog.h"
//
#include "base/compiler.h"
#include "environmentvariablesdialog.h"
//
#include <QFileDialog>
#include <QMessageBox>
#include <initializer_list>

AdvancedCompilerSettingsDialog::AdvancedCompilerSettingsDialog(QWidget *parent)
    : QDialog(parent), ui(new Ui::AdvancedCompilerSettingsDialog) {
	ui->setupUi(this);
#ifndef Q_OS_WIN
	ui->sandboxGroup->hide();
#endif
	editCompiler = new Compiler(this);
	ui->bytecodeExtension->setValidator(
	    new QRegularExpressionValidator(QRegularExpression("(\\w+;)*\\w+"), this));
	ui->configurationSelect->setLineEdit(new QLineEdit(this));
	connect(ui->typeSelect, qOverload<int>(&QComboBox::currentIndexChanged), this,
	        &AdvancedCompilerSettingsDialog::compilerTypeChanged);
	connect(ui->compilerLocation, &QLineEdit::textChanged, this,
	        [this](const QString &text) { editCompiler->setCompilerLocation(text); });
	connect(ui->interpreterLocation, &QLineEdit::textChanged, this,
	        [this](const QString &text) { editCompiler->setInterpreterLocation(text); });
	connect(ui->compilerSelectButton, &QToolButton::clicked, this,
	        [this]() { selectExecutablePath(ui->compilerLocation, tr("Select Compiler's Location")); });
	connect(ui->interpreterSelectButton, &QToolButton::clicked, this,
	        [this]() { selectExecutablePath(ui->interpreterLocation, tr("Select Interpreter's Location")); });
	connect(ui->bytecodeExtension, &QLineEdit::textChanged, this,
	        [this](const QString &text) { editCompiler->setBytecodeExtensions(text); });
	connect(ui->timeLimitRatio, qOverload<double>(&QDoubleSpinBox::valueChanged), this,
	        [this](double value) { editCompiler->setTimeLimitRatio(value); });
	connect(ui->memoryLimitRatio, qOverload<double>(&QDoubleSpinBox::valueChanged), this,
	        [this](double value) { editCompiler->setMemoryLimitRatio(value); });
	connect(ui->disableMemoryLimit, &QCheckBox::checkStateChanged, this, [this]() {
		const bool check = ui->disableMemoryLimit->isChecked();
		editCompiler->setDisableMemoryLimitCheck(check);
		ui->memoryLimitRatioLabel->setEnabled(! check);
		ui->memoryLimitRatio->setEnabled(! check);
	});
	connect(ui->interpreterAsWatcher, &QCheckBox::checkStateChanged, this,
	        [this]() { editCompiler->setInterpreterAsWatcher(ui->interpreterAsWatcher->isChecked()); });
	connect(ui->configurationSelect, qOverload<int>(&QComboBox::currentIndexChanged), this,
	        &AdvancedCompilerSettingsDialog::configurationIndexChanged);
	connect(ui->configurationSelect, &QComboBox::editTextChanged, this,
	        &AdvancedCompilerSettingsDialog::configurationTextChanged);
	connect(ui->deleteConfigurationButton, &QToolButton::clicked, this,
	        &AdvancedCompilerSettingsDialog::deleteConfiguration);
	connect(ui->compilerArguments, &QLineEdit::textChanged, this, [this](const QString &text) {
		if (ui->configurationSelect->isEnabled())
			editCompiler->setCompilerArguments(ui->configurationSelect->currentIndex(), text);
	});
	connect(ui->interpreterArguments, &QLineEdit::textChanged, this, [this](const QString &text) {
		if (ui->configurationSelect->isEnabled())
			editCompiler->setInterpreterArguments(ui->configurationSelect->currentIndex(), text);
	});
	connect(ui->environmentVariablesButton, &QPushButton::clicked, this,
	        &AdvancedCompilerSettingsDialog::environmentVariablesButtonClicked);
}

AdvancedCompilerSettingsDialog::~AdvancedCompilerSettingsDialog() { delete ui; }

QSize AdvancedCompilerSettingsDialog::sizeHint() const {
	const auto content = ui->settingsContents->sizeHint().expandedTo(ui->settingsContents->minimumSizeHint());
	const auto preferred = QDialog::sizeHint() - ui->settingsScrollArea->sizeHint() + content;
	return preferred.expandedTo(QSize(667, ui->sandboxGroup->isHidden() ? 490 : 684));
}

void AdvancedCompilerSettingsDialog::resetEditCompiler(Compiler *compiler) {
	configCount = 0;
	editCompiler->copyFrom(compiler);
	ui->typeSelect->setCurrentIndex(int(editCompiler->getCompilerType()));
	compilerTypeChanged();
	ui->compilerLocation->setText(editCompiler->getCompilerLocation());
	ui->interpreterLocation->setText(editCompiler->getInterpreterLocation());
	ui->bytecodeExtension->setText(editCompiler->getBytecodeExtensions().join(";"));
	ui->timeLimitRatio->setValue(editCompiler->getTimeLimitRatio());
	ui->memoryLimitRatio->setValue(editCompiler->getMemoryLimitRatio());
	ui->disableMemoryLimit->setChecked(editCompiler->getDisableMemoryLimitCheck());
	ui->interpreterAsWatcher->setChecked(editCompiler->getInterpreterAsWatcher());
	const auto &sandbox = editCompiler->getSandboxSettings();
	ui->sandboxGroup->setChecked(sandbox.enabled);
	ui->sandboxRuntime->setCurrentIndex(sandbox.runtime);
	ui->sandboxDirectories->setPlainText(sandbox.readOnlyDirectories.join('\n'));
	ui->sandboxTimeout->setValue(sandbox.preparationTimeLimit / 1000);
	ui->memoryLimitRatio->setEnabled(! editCompiler->getDisableMemoryLimitCheck());
	QStringList configurationNames = editCompiler->getConfigurationNames();
	ui->configurationSelect->setEnabled(false);

	for (int i = 0; i < configurationNames.size(); i++) {
		ui->configurationSelect->addItem(configurationNames[i]);
	}

	ui->configurationSelect->addItem(tr("Add new ..."));
	ui->configurationSelect->setEnabled(true);
	ui->configurationSelect->setCurrentIndex(0);
	configurationIndexChanged();
}

auto AdvancedCompilerSettingsDialog::getEditCompiler() const -> Compiler * { return editCompiler; }

void AdvancedCompilerSettingsDialog::accept() {
	SandboxSettings sandbox;
	sandbox.enabled = ui->sandboxGroup->isChecked();
	sandbox.runtime = SandboxSettings::Runtime(ui->sandboxRuntime->currentIndex());
	sandbox.preparationTimeLimit = ui->sandboxTimeout->value() * 1000;
	for (const auto &line : ui->sandboxDirectories->toPlainText().split('\n', Qt::SkipEmptyParts)) {
		const auto directory = line.trimmed();
		if (directory.isEmpty())
			continue;
		sandbox.readOnlyDirectories.append(directory);
	}
	editCompiler->setSandboxSettings(sandbox);
	const auto requireEnabledField = [this](QLineEdit *field, const QString &message) {
		if (! field->isEnabled() || ! field->text().isEmpty())
			return true;
		field->setFocus();
		QMessageBox::warning(this, tr("Error"), message, QMessageBox::Close);
		return false;
	};
	if (! requireEnabledField(ui->compilerLocation, tr("Empty compiler's Location!")) ||
	    ! requireEnabledField(ui->interpreterLocation, tr("Empty interpreter's Location!")) ||
	    ! requireEnabledField(ui->bytecodeExtension, tr("Empty Byte-code Extensions!")))
		return;

	const QStringList &configurationNames = editCompiler->getConfigurationNames();

	for (int j = 0; j < configurationNames.size(); j++) {
		if (configurationNames[j].isEmpty()) {
			ui->configurationSelect->setCurrentIndex(j);
			ui->configurationSelect->setFocus();
			QMessageBox::warning(this, tr("Error"), tr("Empty configuration name!"), QMessageBox::Close);
			return;
		}

		if (configurationNames.count(configurationNames[j]) > 1) {
			ui->configurationSelect->setCurrentIndex(j);
			ui->configurationSelect->setFocus();
			const auto text = tr("Configuration %1 appears more than once!").arg(configurationNames[j]);
#if QT_VERSION >= QT_VERSION_CHECK(6, 13, 0)
			QMessageBox::warning(this, tr("Error"), text, Qt::PlainText,
			                     QMessageBox::StandardButtons{QMessageBox::Close});
#else
			QMessageBox box(QMessageBox::Warning, tr("Error"), {}, QMessageBox::Close, this);
			box.setTextFormat(Qt::PlainText);
			box.setText(text);
			box.exec();
#endif
			return;
		}

		if (configurationNames[j] == "disable") {
			ui->configurationSelect->setCurrentIndex(j);
			ui->configurationSelect->setFocus();
			QMessageBox::warning(this, tr("Error"), tr("Invalid configuration name \"disable\"!"),
			                     QMessageBox::Close);
			return;
		}
	}

	QDialog::accept();
}

void AdvancedCompilerSettingsDialog::compilerTypeChanged() {
	const auto type = static_cast<Compiler::CompilerType>(ui->typeSelect->currentIndex());
	editCompiler->setCompilerType(type);
	const auto setEnabled = [](bool enabled, std::initializer_list<QWidget *> widgets) {
		for (auto *widget : widgets)
			widget->setEnabled(enabled);
	};
	setEnabled(type != Compiler::Typical,
	           {ui->interpreterLabel, ui->interpreterLocation, ui->interpreterSelectButton,
	            ui->interpreterArgumentsLabel, ui->interpreterArguments, ui->interpreterAsWatcher});
	setEnabled(type == Compiler::InterpretiveWithByteCode,
	           {ui->bytecodeExtensionLabel, ui->bytecodeExtension});
	setEnabled(type != Compiler::InterpretiveWithoutByteCode,
	           {ui->compilerLabel, ui->compilerLocation, ui->compilerSelectButton, ui->compilerArgumentsLabel,
	            ui->compilerArguments});
}

void AdvancedCompilerSettingsDialog::selectExecutablePath(QLineEdit *target, const QString &title) {
#ifdef Q_OS_WIN32
	const QString filter = tr("Executable files (*.exe)");
#else
	const QString filter = tr("Executable files (*.*)");
#endif
	QString location = QFileDialog::getOpenFileName(this, title, QDir::rootPath(), filter);
	if (! location.isEmpty()) {
		location.replace('/', QDir::separator());
		target->setText(location);
	}
}

void AdvancedCompilerSettingsDialog::configurationIndexChanged() {
	if (! ui->configurationSelect->isEnabled())
		return;

	int index = ui->configurationSelect->currentIndex();

	if (index == -1)
		return;

	if (index == ui->configurationSelect->count() - 1) {
		ui->configurationSelect->setItemText(index, tr("New configuration %1").arg(++configCount));
		editCompiler->addConfiguration(ui->configurationSelect->currentText(), "", "");
		ui->compilerArguments->clear();
		ui->interpreterArguments->clear();
		ui->configurationSelect->addItem(tr("Add new ..."));
		ui->configurationSelect->lineEdit()->setSelection(0, ui->configurationSelect->currentText().length());
	} else {
		ui->configurationSelect->lineEdit()->setText(ui->configurationSelect->itemText(index));
		ui->compilerArguments->setText(editCompiler->getCompilerArguments().at(index));
		ui->interpreterArguments->setText(editCompiler->getInterpreterArguments().at(index));
	}

	ui->deleteConfigurationButton->setEnabled(index > 0);
}

void AdvancedCompilerSettingsDialog::configurationTextChanged() {
	if (! ui->configurationSelect->isEnabled())
		return;

	if (ui->configurationSelect->currentIndex() == 0) {
		if (ui->configurationSelect->lineEdit()->text() != "default") {
			ui->configurationSelect->lineEdit()->setText("default");
		}
	} else {
		ui->configurationSelect->setItemText(ui->configurationSelect->currentIndex(),
		                                     ui->configurationSelect->lineEdit()->text());
		editCompiler->setConfigName(ui->configurationSelect->currentIndex(),
		                            ui->configurationSelect->lineEdit()->text());
	}
}

void AdvancedCompilerSettingsDialog::deleteConfiguration() {
	int index = ui->configurationSelect->currentIndex();

	if (index + 1 < ui->configurationSelect->count() - 1) {
		ui->configurationSelect->setCurrentIndex(index + 1);
	} else {
		ui->configurationSelect->setCurrentIndex(index - 1);
	}

	editCompiler->deleteConfiguration(index);
	ui->configurationSelect->removeItem(index);
}

void AdvancedCompilerSettingsDialog::environmentVariablesButtonClicked() {
	EnvironmentVariablesDialog dialog(this);
	dialog.setProcessEnvironment(editCompiler->getEnvironment());
	if (dialog.exec() == QDialog::Accepted)
		editCompiler->setEnvironment(dialog.getProcessEnvironment());
}
