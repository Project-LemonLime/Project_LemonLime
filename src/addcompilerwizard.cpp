/*
 * SPDX-FileCopyrightText: 2011-2018 Project Lemon, Zhipeng Jia
 * SPDX-FileCopyrightText: 2018-2019 Project LemonPlus, Dust1404
 * SPDX-FileCopyrightText: 2019-2022 Project LemonLime
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 */

#include "addcompilerwizard.h"
#include "ui_addcompilerwizard.h"

#include "base/compiler.h"

#include <QFileDialog>
#include <QMessageBox>
#include <QStandardPaths>
#include <initializer_list>

AddCompilerWizard::AddCompilerWizard(QWidget *parent) : QWizard(parent), ui(new Ui::AddCompilerWizard) {

	setWizardStyle(ModernStyle);

	ui->setupUi(this);
	ui->sourceFileExtensions->setValidator(
	    new QRegularExpressionValidator(QRegularExpression("(\\w+;)*\\w+"), this));
	ui->bytecodeFileExtensions->setValidator(
	    new QRegularExpressionValidator(QRegularExpression("(\\w+;)*\\w+"), this));
	ui->javaMemoryLimit->setValidator(new QIntValidator(64, 2048, this));

	const auto setIfEmpty = [](QLineEdit *target, const QStringList &candidates) {
		if (! target->text().isEmpty())
			return;

		for (const auto &candidate : candidates) {
			const auto executable = QStandardPaths::findExecutable(candidate);
			if (! executable.isEmpty()) {
				target->setText(QDir::toNativeSeparators(executable));
				return;
			}
		}
	};

	setIfEmpty(ui->gccPath, {"gcc"});
	setIfEmpty(ui->gppPath, {"g++"});
	setIfEmpty(ui->fpcPath, {"fpc"});
	setIfEmpty(ui->javacPath, {"javac"});
	setIfEmpty(ui->javaPath, {"java"});
	setIfEmpty(ui->pythonPath, {"python"});
	connect(ui->typeSelect, qOverload<int>(&QComboBox::currentIndexChanged), this,
	        &AddCompilerWizard::compilerTypeChanged);
#ifdef Q_OS_WIN32
	const QString execFilter = tr("Executable files (*.exe)");
	const auto toolFilter = [](const char *name) { return QString("%1 (%1.exe)").arg(name); };
#else
	const QString execFilter = tr("Executable files (*.*)");
	const auto toolFilter = [](const char *name) { return QString("%1 (%1)").arg(name); };
#endif
	const QString compilerTitle = tr("Select Compiler's Location");
	const QString interpreterTitle = tr("Select Interpreter's Location");
	const auto bindSelect = [this](QToolButton *button, QLineEdit *target, const QString &title,
	                               const QString &filter) {
		connect(button, &QToolButton::clicked, this,
		        [this, target, title, filter]() { selectExecutablePath(target, title, filter); });
	};
	bindSelect(ui->compilerSelectButton, ui->compilerLocation, compilerTitle, execFilter);
	bindSelect(ui->interpreterSelectButton, ui->interpreterLocation, interpreterTitle, execFilter);
	bindSelect(ui->gccSelectButton, ui->gccPath, compilerTitle, toolFilter("gcc"));
	bindSelect(ui->gppSelectButton, ui->gppPath, compilerTitle, toolFilter("g++"));
	bindSelect(ui->fpcSelectButton, ui->fpcPath, compilerTitle, toolFilter("fpc"));
	bindSelect(ui->fbcSelectButton, ui->fbcPath, compilerTitle, toolFilter("fbc"));
	bindSelect(ui->javacSelectButton, ui->javacPath, compilerTitle, toolFilter("javac"));
	bindSelect(ui->javaSelectButton, ui->javaPath, interpreterTitle, toolFilter("java"));
	bindSelect(ui->pythonSelectButton, ui->pythonPath, interpreterTitle, toolFilter("python"));
}

AddCompilerWizard::~AddCompilerWizard() { delete ui; }

auto AddCompilerWizard::getCompilerList() const -> const QList<Compiler *> & { return compilerList; }

auto AddCompilerWizard::nextId() const -> int {
	if (currentId() == 0) {
		if (ui->customRadioButton->isChecked()) {
			return 1;
		}

		return 2;
	}

	if (currentId() == 3)
		return -1;

	return 3;
}

auto AddCompilerWizard::validateCurrentPage() -> bool {
	const auto requireField = [this](bool enabled, QLineEdit *field, const QString &message) {
		if (! enabled || ! field->text().isEmpty())
			return true;
		field->setFocus();
		QMessageBox::warning(this, tr("Error"), message, QMessageBox::Close);
		return false;
	};

	if (currentId() == 1) {
		if (! requireField(true, ui->compilerName, tr("Empty compiler name!")) ||
		    ! requireField(ui->compilerLocation->isEnabled(), ui->compilerLocation,
		                   tr("Empty compiler location!")) ||
		    ! requireField(ui->interpreterLocation->isEnabled(), ui->interpreterLocation,
		                   tr("Empty interpreter location!")) ||
		    ! requireField(true, ui->sourceFileExtensions, tr("Empty source file extensions!")) ||
		    ! requireField(ui->bytecodeFileExtensions->isEnabled(), ui->bytecodeFileExtensions,
		                   tr("Empty byte-code file extensions!")))
			return false;

		QString text;
		text += tr("[Custom Compiler]") + "\n";
		text += tr("Compiler Name: ") + ui->compilerName->text() + "\n";
		text += tr("Compiler Type: ") + ui->typeSelect->currentText() + "\n";

		if (ui->compilerLocation->isEnabled()) {
			text += tr("Compiler\'s Location: ") + ui->compilerLocation->text() + "\n";
		}

		if (ui->interpreterLocation->isEnabled()) {
			text += tr("Interpreter\'s Location: ") + ui->interpreterLocation->text() + "\n";
		}

		text += tr("Source File Extensions: ") + ui->sourceFileExtensions->text() + "\n";

		if (ui->bytecodeFileExtensions->isEnabled()) {
			text += tr("Byte-code File Extensions: ") + ui->bytecodeFileExtensions->text() + "\n";
		}

		if (ui->defaultCompilerArguments->isEnabled()) {
			text += tr("Default Compiler\'s Arguments: ") + ui->defaultCompilerArguments->text() + "\n";
		}

		if (ui->defaultInterpreterArguments->isEnabled()) {
			text += tr("Default Interpreter\'s Arguments: ") + ui->defaultInterpreterArguments->text() + "\n";
		}

		ui->logViewer->setPlainText(text);
	}

	if (currentId() == 2) {
		if (! requireField(ui->gccGroupBox->isEnabled(), ui->gccPath, tr("Empty gcc path!")) ||
		    ! requireField(ui->gppGroupBox->isEnabled(), ui->gppPath, tr("Empty g++ path!")) ||
		    ! requireField(ui->fpcGroupBox->isEnabled(), ui->fpcPath, tr("Empty fpc path!")) ||
		    ! requireField(ui->fbcGroupBox->isEnabled(), ui->fbcPath, tr("Empty fbc path!")) ||
		    ! requireField(ui->javaGroupBox->isEnabled(), ui->javacPath, tr("Empty javac path!")) ||
		    ! requireField(ui->javaGroupBox->isEnabled(), ui->javaPath, tr("Empty java path!")) ||
		    ! requireField(ui->pythonGroupBox->isEnabled(), ui->pythonPath, tr("Empty python path!")))
			return false;

		QString text;

		if (ui->gccGroupBox->isEnabled()) {
			text += tr("[gcc Compiler]") + "\n";
			text += tr("gcc Path: ") + ui->gccPath->text() + "\n";

			if (ui->gccRecommendedCheck->isChecked()) {
				text += tr("Add recommended configurations") + "\n";
			}

			text += "\n";
		}

		if (ui->gppGroupBox->isEnabled()) {
			text += tr("[g++ Compiler]") + "\n";
			text += tr("g++ Path: ") + ui->gppPath->text() + "\n";

			if (ui->gppRecommendedCheck->isChecked()) {
				text += tr("Add recommended configurations") + "\n";
			}

			text += "\n";
		}

		if (ui->fpcGroupBox->isEnabled()) {
			text += tr("[fpc Compiler]") + "\n";
			text += tr("fpc Path: ") + ui->fpcPath->text() + "\n";

			if (ui->fpcRecommendedCheck->isChecked()) {
				text += tr("Add recommended configurations") + "\n";
			}

			text += "\n";
		}

		if (ui->fbcGroupBox->isEnabled()) {
			text += tr("[fbc Compiler]") + "\n";
			text += tr("fbc Path: ") + ui->fbcPath->text() + "\n\n";
		}

		if (ui->javaGroupBox->isEnabled()) {
			text += tr("[Java Compiler]") + "\n";
			text += tr("javac Path: ") + ui->javacPath->text() + "\n";
			text += tr("java Path: ") + ui->javaPath->text() + "\n";
			text += tr("Memory Limit: %1 MiB").arg(ui->javaMemoryLimit->text()) + "\n";
			text += "\n";
		}

		if (ui->pythonGroupBox->isEnabled()) {
			text += tr("[Python Compiler]") + "\n";
			text += tr("python Path: ") + ui->pythonPath->text() + "\n";
			text += "\n";
		}

		ui->logViewer->setPlainText(text);
	}

	return true;
}

void AddCompilerWizard::compilerTypeChanged() {
	const int type = ui->typeSelect->currentIndex();
	const auto setEnabled = [](bool enabled, std::initializer_list<QWidget *> widgets) {
		for (auto *widget : widgets)
			widget->setEnabled(enabled);
	};
	setEnabled(type != 0, {ui->interpreterLocationLabel, ui->interpreterLocation, ui->interpreterSelectButton,
	                       ui->defaultInterpreterArgumentsLabel, ui->defaultInterpreterArguments});
	setEnabled(type == 1, {ui->bytecodeFileExtensionsLabel, ui->bytecodeFileExtensions});
	setEnabled(type != 2, {ui->compilerLocationLabel, ui->compilerLocation, ui->compilerSelectButton,
	                       ui->defaultCompilerArgumentsLabel, ui->defaultCompilerArguments});
}

void AddCompilerWizard::selectExecutablePath(QLineEdit *target, const QString &title, const QString &filter) {
	QString location = QFileDialog::getOpenFileName(this, title, QDir::rootPath(), filter);
	if (! location.isEmpty()) {
		location.replace('/', QDir::separator());
		target->setText(location);
	}
}

void AddCompilerWizard::accept() {
	if (ui->customRadioButton->isChecked()) {
		auto *compiler = new Compiler;
		compiler->setCompilerType(static_cast<Compiler::CompilerType>(ui->typeSelect->currentIndex()));
		compiler->setCompilerName(ui->compilerName->text());
		compiler->setCompilerLocation(ui->compilerLocation->text());
		compiler->setInterpreterLocation(ui->interpreterLocation->text());
		compiler->setSourceExtensions(ui->sourceFileExtensions->text());
		compiler->setBytecodeExtensions(ui->bytecodeFileExtensions->text());
		compiler->addConfiguration("default", ui->defaultCompilerArguments->text(),
		                           ui->defaultInterpreterArguments->text());
		compilerList.append(compiler);
	}

	if (ui->builtinRadioButton->isChecked()) {
		struct GnuStandard {
			const char *label;
			const char *flag;
			bool withO3;
		};
		const auto addGnuCompiler = [this](const QString &name, const QString &location,
		                                   const QString &extensions, bool addRecommended,
		                                   std::initializer_list<GnuStandard> standards) {
			auto *compiler = new Compiler;
			compiler->setCompilerName(name);
			compiler->setCompilerLocation(location);
			compiler->setSourceExtensions(extensions);
#ifdef Q_OS_WIN32
			const QString stackArg = " -Wl,--stack=2147483647";
#else
			const QString stackArg;
#endif
			compiler->addConfiguration("default", "-o %s %s.* -lm" + stackArg, "");
			if (addRecommended) {
				for (const auto &std : standards) {
					const QString base = QString("-o %s %s.* -lm -std=%1").arg(std.flag);
					compiler->addConfiguration(std.label, base + stackArg, "");
					compiler->addConfiguration(QString("%1 O2").arg(std.label), base + " -O2" + stackArg, "");
					if (std.withO3)
						compiler->addConfiguration(QString("%1 O3").arg(std.label), base + " -O3" + stackArg,
						                           "");
				}
#ifdef Q_OS_LINUX
				for (const auto &std : standards) {
					compiler->addConfiguration(
					    QString("%1 UB Catching").arg(std.label),
					    QString("-o %s %s.* -lm -std=%1 -fsanitize=undefined").arg(std.flag) + stackArg, "");
				}
#endif
			}
#ifdef Q_OS_WIN32
			QProcessEnvironment environment;
			QString path = QFileInfo(location).absolutePath();
			path.replace('/', QDir::separator());
			environment.insert("PATH", path);
			compiler->setEnvironment(environment);
#endif
			compilerList.append(compiler);
		};

		if (ui->gccGroupBox->isEnabled()) {
			addGnuCompiler(
			    "gcc", ui->gccPath->text(), "c", ui->gccRecommendedCheck->isChecked(),
			    {{"C89", "c89", false}, {"C99", "c99", false}, {"C11", "c11", false}, {"C17", "c17", true}});
		}

		if (ui->gppGroupBox->isEnabled()) {
			addGnuCompiler("g++", ui->gppPath->text(), "cpp;cc;cxx", ui->gppRecommendedCheck->isChecked(),
			               {{"C++98", "c++98", false},
			                {"C++03", "c++03", false},
			                {"C++11", "c++11", false},
			                {"C++14", "c++14", false},
			                {"C++17", "c++17", true},
			                {"C++20", "c++20", true}});
		}

		if (ui->fpcGroupBox->isEnabled()) {
			auto *compiler = new Compiler;
			compiler->setCompilerName("fpc");
			compiler->setCompilerLocation(ui->fpcPath->text());
			compiler->setSourceExtensions("pas;pp;inc");
			compiler->addConfiguration("default", "%s.*", "");

			if (ui->fpcRecommendedCheck->isChecked()) {
				compiler->addConfiguration("O2", "%s.* -O2", "");
			}

			compilerList.append(compiler);
		}

		if (ui->fbcGroupBox->isEnabled()) {
			auto *compiler = new Compiler;
			compiler->setCompilerName("fbc");
			compiler->setCompilerLocation(ui->fbcPath->text());
			compiler->setSourceExtensions("bas");
			compiler->addConfiguration("default", "%s.*", "");
			compilerList.append(compiler);
		}

		if (ui->javaGroupBox->isEnabled()) {
			auto *compiler = new Compiler;
			compiler->setCompilerName("jdk");
			compiler->setCompilerType(Compiler::InterpretiveWithByteCode);
			compiler->setCompilerLocation(ui->javacPath->text());
			compiler->setInterpreterLocation(ui->javaPath->text());
			compiler->setSourceExtensions("java");
			compiler->setBytecodeExtensions("class");
			compiler->setTimeLimitRatio(5);
			compiler->setDisableMemoryLimitCheck(true);
			compiler->addConfiguration("default", "%s.*",
			                           QString("-Xmx%1m %s").arg(ui->javaMemoryLimit->text()));
			compilerList.append(compiler);
		}

		if (ui->pythonGroupBox->isEnabled()) {
			auto *compiler = new Compiler;
			compiler->setCompilerName("python");
			compiler->setSourceExtensions("py");
			compiler->setTimeLimitRatio(10);
			compiler->setMemoryLimitRatio(5);
			compiler->setCompilerType(Compiler::InterpretiveWithoutByteCode);
			compiler->setInterpreterLocation(ui->pythonPath->text());
			compiler->addConfiguration("default", "", "%s.*");
			compilerList.append(compiler);
		}
	}

	QWizard::accept();
}
