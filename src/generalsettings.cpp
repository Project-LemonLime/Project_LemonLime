/*
 * SPDX-FileCopyrightText: 2011-2018 Project Lemon, Zhipeng Jia
 * SPDX-FileCopyrightText: 2018-2019 Project LemonPlus, Dust1404
 * SPDX-FileCopyrightText: 2019-2022 Project LemonLime
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 */

#include "generalsettings.h"
#include "ui_generalsettings.h"
//
#include "base/LemonLog.hpp"
#include "base/LemonTranslator.hpp"
#include "base/settings.h"
//
#include <QMessageBox>
#include <QThread>
//
#define LEMON_MODULE_NAME "GeneralSettings"

GeneralSettings::GeneralSettings(QWidget *parent) : QWidget(parent), ui(new Ui::GeneralSettings) {
	ui->setupUi(this);

	auto langs = LemonLimeTranslator->GetAvailableLanguages();
	if (! langs.empty()) {
		ui->languageComboBox->clear();
		ui->languageComboBox->addItems(langs);
	} else {
		ui->languageComboBox->setDisabled(true);
		ui->languageComboBox->setToolTip("Cannot find any language providers.");
	}

	ui->defaultFullScore->setValidator(new QIntValidator(1, Settings::upperBoundForFullScore(), this));
	ui->defaultTimeLimit->setValidator(new QIntValidator(1, Settings::upperBoundForTimeLimit(), this));
	ui->defaultExtraTimeRatio->setValidator(
	    new QDoubleValidator(0.0, Settings::upperBoundForExtraTimeRatio(), 6, this));
	ui->defaultMemoryLimit->setValidator(new QIntValidator(1, Settings::upperBoundForMemoryLimit(), this));
	ui->compileTimeLimit->setValidator(new QIntValidator(1, Settings::upperBoundForTimeLimit(), this));
	ui->specialJudgeTimeLimit->setValidator(new QIntValidator(1, Settings::upperBoundForTimeLimit(), this));
	ui->fileSizeLimit->setValidator(new QIntValidator(1, Settings::upperBoundForFileSizeLimit(), this));
	ui->rejudgeTimes->setValidator(new QIntValidator(0, Settings::upperBoundForRejudgeTimes(), this));
	ui->maxJudgingThreads->setValidator(new QIntValidator(1, QThread::idealThreadCount() * 2, this));
	ui->inputFileExtensions->setValidator(
	    new QRegularExpressionValidator(QRegularExpression("(\\w+;)*\\w+"), this));
	ui->outputFileExtensions->setValidator(
	    new QRegularExpressionValidator(QRegularExpression("(\\w+;)*\\w+"), this));
	connect(ui->defaultFullScore, &QLineEdit::textChanged, this,
	        [this](const QString &text) { editSettings->setDefaultFullScore(text.toInt()); });
	connect(ui->defaultTimeLimit, &QLineEdit::textChanged, this,
	        [this](const QString &text) { editSettings->setDefaultTimeLimit(text.toInt()); });
	connect(ui->defaultMemoryLimit, &QLineEdit::textChanged, this,
	        [this](const QString &text) { editSettings->setDefaultMemoryLimit(text.toInt()); });
	connect(ui->compileTimeLimit, &QLineEdit::textChanged, this,
	        [this](const QString &text) { editSettings->setCompileTimeLimit(text.toInt()); });
	connect(ui->specialJudgeTimeLimit, &QLineEdit::textChanged, this,
	        [this](const QString &text) { editSettings->setSpecialJudgeTimeLimit(text.toInt()); });
	connect(ui->fileSizeLimit, &QLineEdit::textChanged, this,
	        [this](const QString &text) { editSettings->setFileSizeLimit(text.toInt()); });
	connect(ui->rejudgeTimes, &QLineEdit::textChanged, this,
	        [this](const QString &text) { editSettings->setRejudgeTimes(text.toInt()); });
	connect(ui->maxJudgingThreads, &QLineEdit::textChanged, this,
	        [this](const QString &text) { editSettings->setMaxJudgingThreads(text.toInt()); });
	connect(ui->defaultExtraTimeRatio, &QLineEdit::textChanged, this,
	        [this](const QString &text) { editSettings->setDefaultExtraTimeRatio(text.toDouble()); });
	connect(ui->inputFileExtensions, &QLineEdit::textChanged, this,
	        [this](const QString &text) { editSettings->setInputFileExtensions(text); });
	connect(ui->outputFileExtensions, &QLineEdit::textChanged, this,
	        [this](const QString &text) { editSettings->setOutputFileExtensions(text); });
	connect(ui->languageComboBox, &QComboBox::currentTextChanged, this,
	        [this](const QString &text) { editSettings->setUiLanguage(text); });
	connect(ui->preventSleepWhileJudging, &QCheckBox::toggled, this,
	        [this](bool checked) { editSettings->setPreventSleepWhileJudging(checked); });
}

GeneralSettings::~GeneralSettings() { delete ui; }

void GeneralSettings::resetEditSettings(Settings *settings) {
	editSettings = settings;
	ui->defaultFullScore->setText(QString("%1").arg(editSettings->getDefaultFullScore()));
	ui->defaultTimeLimit->setText(QString("%1").arg(editSettings->getDefaultTimeLimit()));
	ui->defaultExtraTimeRatio->setText(QString("%1").arg(editSettings->getDefaultExtraTimeRatio()));
	ui->defaultMemoryLimit->setText(QString("%1").arg(editSettings->getDefaultMemoryLimit()));
	ui->compileTimeLimit->setText(QString("%1").arg(editSettings->getCompileTimeLimit()));
	ui->specialJudgeTimeLimit->setText(QString("%1").arg(editSettings->getSpecialJudgeTimeLimit()));
	ui->fileSizeLimit->setText(QString("%1").arg(editSettings->getFileSizeLimit()));
	ui->rejudgeTimes->setText(QString("%1").arg(editSettings->getRejudgeTimes()));
	ui->maxJudgingThreads->setText(QString("%1").arg(editSettings->getMaxJudgingThreads()));
	ui->inputFileExtensions->setText(editSettings->getInputFileExtensions().join(";"));
	ui->outputFileExtensions->setText(editSettings->getOutputFileExtensions().join(";"));
	ui->languageComboBox->setCurrentText(editSettings->getUiLanguage());
	ui->preventSleepWhileJudging->setChecked(editSettings->getPreventSleepWhileJudging());
}

auto GeneralSettings::checkValid() -> bool {
	const auto requireField = [this](QLineEdit *field, const QString &message) {
		if (! field->text().isEmpty())
			return true;
		field->setFocus();
		QMessageBox::warning(this, tr("Error"), message, QMessageBox::Close);
		return false;
	};
	return requireField(ui->defaultFullScore, tr("Empty default full score!")) &&
	       requireField(ui->defaultTimeLimit, tr("Empty default time limit!")) &&
	       requireField(ui->defaultExtraTimeRatio, tr("Empty default extra time ratio!")) &&
	       requireField(ui->defaultMemoryLimit, tr("Empty default memory limit!")) &&
	       requireField(ui->compileTimeLimit, tr("Empty compile time limit!")) &&
	       requireField(ui->specialJudgeTimeLimit, tr("Empty special judge time limit!")) &&
	       requireField(ui->fileSizeLimit, tr("Empty source file size limit!")) &&
	       requireField(ui->rejudgeTimes, tr("Empty maximum rejudge times!"));
}
