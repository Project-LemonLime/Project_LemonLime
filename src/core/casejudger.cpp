/*
 * SPDX-FileCopyrightText: 2011-2018 Project Lemon, Zhipeng Jia
 * SPDX-FileCopyrightText: 2018-2019 Project LemonPlus, Dust1404
 * SPDX-FileCopyrightText: 2019-2022 Project LemonLime
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 */

#include "casejudger.h"
#include "LemonType.hpp"
#include "base/LemonLog.hpp"
#include "base/settings.h"
#include "core/task.h"
#ifdef Q_OS_WIN
#include "windowsprocessutils.h"
#endif

#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QRegularExpression>
#include <QTextStream>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>

#define LEMON_MODULE_NAME "CaseJudger"

namespace {

	using OutputFile = std::unique_ptr<FILE, decltype(&fclose)>;

	auto openOutputFile(const QString &fileName) -> OutputFile {
		return {fopen(fileName.toLocal8Bit().constData(), "r"), &fclose};
	}

	auto startSpecialJudge(QProcess &judge, const QString &standardErrorFile) -> bool {
#ifdef Q_OS_WIN
		Lemon::Windows::Handle output;
		if (! standardErrorFile.isEmpty()) {
			// Another process starting concurrently can inherit this handle. Allow cleanup while it runs.
			SECURITY_ATTRIBUTES attributes{sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
			const QString path = QDir::toNativeSeparators(standardErrorFile);
			output.reset(CreateFileW(Lemon::Windows::wide(path), GENERIC_WRITE,
			                         FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, &attributes,
			                         CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr));
			if (! output)
				return false;

			judge.setCreateProcessArgumentsModifier(
			    [handle = output.get()](QProcess::CreateProcessArguments *args) {
				    args->startupInfo->hStdError = handle;
			    });
		}
#else
		if (! standardErrorFile.isEmpty())
			judge.setStandardErrorFile(standardErrorFile);
#endif
		judge.start();
		return judge.waitForStarted(-1);
	}

	auto testlibScore(const QString &message, int fullScore) -> int {
		if (message.startsWith("ok"))
			return fullScore;
		if (message.startsWith("FAIL"))
			return -1;

		static const QRegularExpression partial(R"(^partially correct \((\d+)\))");
		if (const auto match = partial.match(message); match.hasMatch())
			return match.captured(1).toInt() * fullScore / 100;

		static const QRegularExpression points(R"(^points ([0-9]*\.[0-9]+|[0-9]+))");
		if (const auto match = points.match(message); match.hasMatch())
			return static_cast<int>(match.captured(1).toDouble() * fullScore);

		return 0;
	}

	auto specialJudgeResult(int score, int fullScore) -> ResultState {
		if (score >= fullScore)
			return CorrectAnswer;
		return score == 0 ? WrongAnswer : PartlyCorrect;
	}

	// Keep the checker's score/message files outside the contestant-writable
	// working directory so the contestant cannot tamper with them.
	auto sandboxExternalFilePath(const QString &workingDirectory, const QString &suffix) -> QString {
		const QFileInfo directory(QDir::cleanPath(workingDirectory));
		return directory.dir().filePath(directory.fileName() + suffix);
	}

} // namespace

CaseJudger::CaseJudger() {
	needRejudge = false;
	timeUsed = -1;
	memoryUsed = -1;
	judgedTimes = 0;
}

void CaseJudger::setCancellation(QFuture<void> future) { cancellation = std::move(future); }

void CaseJudger::setExtraTimeRatio(double ratio) { extraTimeRatio = ratio; }

void CaseJudger::setEnvironment(const QProcessEnvironment &env) { environment = env; }

void CaseJudger::setWorkingDirectory(const QString &directory) { workingDirectory = directory; }

void CaseJudger::setSpecialJudgeTimeLimit(int limit) { specialJudgeTimeLimit = limit; }

void CaseJudger::setExecutableFile(const QString &fileName) { executableFile = fileName; }

void CaseJudger::setArguments(const QString &argumentsList) { arguments = argumentsList; }

void CaseJudger::setAnswerFile(const QString &fileName) { answerFile = fileName; }

void CaseJudger::setInputFile(const QString &fileName) { inputFile = fileName; }

void CaseJudger::setOutputFile(const QString &fileName) { outputFile = fileName; }

void CaseJudger::setDiffPath(const QString &path) { diffPath = path; }

void CaseJudger::setTask(const Task *_task) { task = _task; }

void CaseJudger::setFullScore(int score) { fullScore = score; }

void CaseJudger::setTimeLimit(int limit) { timeLimit = limit; }

void CaseJudger::setRawTimeLimit(int limit) { rawTimeLimit = limit; }

void CaseJudger::setMemoryLimit(int limit) { memoryLimit = limit; }

void CaseJudger::setRawMemoryLimit(int limit) { rawMemoryLimit = limit; }

void CaseJudger::setInterpreterAsWatcher(bool use) { interpreterAsWatcher = use; }

void CaseJudger::setSandboxConfiguration(const SandboxSettings &settings, const QString &executable,
                                         const QProcessEnvironment &environment,
                                         const std::shared_ptr<WindowsSandboxSession> &session) {
	sandboxSettings = settings;
	runtimeExecutable = executable;
	runtimeEnvironment = environment;
	sandboxSession = session;
}

auto CaseJudger::getTimeUsed() const -> int { return timeUsed; }

auto CaseJudger::getMemoryUsed() const -> qint64 { return memoryUsed; }

auto CaseJudger::getScore() const -> int { return score; }

auto CaseJudger::getFullScore() const -> int { return fullScore; }

auto CaseJudger::getJudgeTimes() const -> int { return judgedTimes; }

auto CaseJudger::getResult() const -> ResultState { return result; }

auto CaseJudger::getMessage() const -> const QString & { return message; }

auto CaseJudger::getNeedRejudge() const -> bool { return needRejudge; }

// Chunked file reader used by the line/space comparators below.
//
// nextUntilNewLine() / nextUntilSpace() return at most 32 chars per call --
// they do NOT truncate a long line; callers must loop until eof() to consume
// the whole line/token. The 32-byte cap keeps `result` (a fixed-capacity
// std::string reserved at 32) from reallocating, which is the hot path of
// per-test-case comparison.
class BufferedStreamReader {

  public:
	static const int BUFFER_SIZE = 1 << 18; // 256 KiB
	explicit BufferedStreamReader(const QString &filename)
	    : buffer(new char[BUFFER_SIZE]), file(openOutputFile(filename)) {
		result.reserve(32);
		// Start with bufPos == bufEnd so the first peekChar() triggers an
		// fread; avoids a separate "primed?" flag.
		bufPos = buffer.get() + BUFFER_SIZE;
		bufEnd = buffer.get() + BUFFER_SIZE;
		lineNumber = 1;
		isEof = 0;
	}

	BufferedStreamReader(const BufferedStreamReader &) = delete;
	BufferedStreamReader &operator=(const BufferedStreamReader &) = delete;

  private:
	std::unique_ptr<char[]> buffer;
	OutputFile file;
	char *bufEnd, *bufPos;
	bool isEof;
	int lineNumber;
	std::string result; // Fixed Length String,Optimize for speed
	auto peekChar() -> char;
	void tryNextLine();

  public:
	auto valid() const -> bool { return file != nullptr; }
	auto eof() const -> bool { return isEof; }
	auto line() const -> int { return lineNumber; }
	auto nextUntilNewLine() -> std::string_view;
	auto nextUntilSpace() -> std::string_view;
};

auto BufferedStreamReader::peekChar() -> char {
	if (isEof) {
		return '\0';
	}
	if (bufPos == bufEnd) {
		// Buffer drained -- refill. fread returning 0 means real EOF; latch it
		// so further peekChar() calls short-circuit without touching the FILE*.
		bufPos = buffer.get();
		bufEnd = buffer.get() + fread(buffer.get(), 1, BUFFER_SIZE, file.get());
		if (bufPos == bufEnd) {
			isEof = true;
			return '\0';
		}
	}
	return *bufPos;
}

// Consume one line terminator (\n, \r, or \r\n) if the cursor sits on one,
// and bump lineNumber. Idempotent when not on a terminator -- safe to call
// before each token read.
void BufferedStreamReader::tryNextLine() {
	char c = peekChar();
	if (c != '\r' && c != '\n')
		return;
	if (c == '\r')
		bufPos++;
	c = peekChar();
	if (c == '\n')
		bufPos++;
	lineNumber++;
}

// Read up to 32 chars from the current position, stopping at any line
// terminator or EOF. Does NOT consume the terminator -- the next call to
// tryNextLine() (invoked at the top here) will. Returning a chunk shorter
// than 32 chars is the signal that the caller has reached end-of-line/EOF;
// otherwise the caller must call again to read the rest of a long line.
auto BufferedStreamReader::nextUntilNewLine() -> std::string_view {
	result.clear();
	tryNextLine();
	for (int i = 0; i < 32; i++) {
		char c = peekChar();
		if (c == '\n' || c == '\r' || eof())
			break;
		result.push_back(c);
		bufPos++;
	}
	return result;
}

// Skip leading whitespace (advancing lineNumber across newlines), then read
// up to 32 non-space chars. Same chunked-read contract as nextUntilNewLine:
// short return means token end; long tokens must be read across multiple
// calls. Returns an empty view at EOF.
auto BufferedStreamReader::nextUntilSpace() -> std::string_view {
	result.clear();
	for (char c = peekChar(); std::isspace(c) && ! eof(); c = peekChar())
		if (c == '\r' || c == '\n')
			tryNextLine();
		else
			bufPos++;
	if (eof())
		return result;
	for (int i = 0; i < 32; i++) {
		char c = peekChar();
		if (std::isspace(c) || eof())
			break;
		result.push_back(c);
		bufPos++;
	}
	return result;
}

void CaseJudger::compareLineByLine(const QString &contestantOutput) {
	BufferedStreamReader contestantReader(contestantOutput);
	BufferedStreamReader standardOutputReader(outputFile);

	if (! contestantReader.valid()) {
		score = 0;
		result = FileError;
		message = tr(R"(Cannot open contestant's output file)");
		return;
	}

	if (! standardOutputReader.valid()) {
		score = 0;
		result = FileError;
		message = tr(R"(Cannot open standard output file)");
		return;
	}

	while (true) {
		auto contestantLine = contestantReader.nextUntilNewLine();
		auto standardOutputLine = standardOutputReader.nextUntilNewLine();
		if (cancellation.isCanceled())
			return;

		if (contestantReader.eof() && ! standardOutputReader.eof()) {
			score = 0;
			result = WrongAnswer;
			message =
			    tr(R"(On line %1, Contestant's output has less contents)").arg(standardOutputReader.line());
			return;
		}

		if (! standardOutputReader.eof() && contestantReader.eof()) {
			score = 0;
			result = OutputLimitExceeded;
			message =
			    tr(R"(On line %1, Contestant's output has too much contents)").arg(contestantReader.line());
			return;
		}

		if (contestantLine != standardOutputLine) {
			score = 0;
			result = WrongAnswer;
			message = tr(R"(On line %3, Read "%1" but expect "%2")")
			              .arg(contestantLine.data())
			              .arg(standardOutputLine.data())
			              .arg(contestantReader.line());
			return;
		}

		if (contestantReader.eof() && standardOutputReader.eof())
			break;
	}

	score = fullScore;
	result = CorrectAnswer;
}

void CaseJudger::compareIgnoreSpaces(const QString &contestantOutput) {
	BufferedStreamReader contestantReader(contestantOutput);
	BufferedStreamReader standardOutputReader(outputFile);

	if (! contestantReader.valid()) {
		score = 0;
		result = FileError;
		message = tr(R"(Cannot open contestant's output file)");
		return;
	}

	if (! standardOutputReader.valid()) {
		score = 0;
		result = FileError;
		message = tr(R"(Cannot open standard output file)");
		return;
	}

	while (true) {
		auto contestantLine = contestantReader.nextUntilSpace();
		auto standardOutputLine = standardOutputReader.nextUntilSpace();
		if (cancellation.isCanceled())
			return;

		if (contestantLine == standardOutputLine) {
			if (contestantReader.eof() && standardOutputReader.eof())
				break;

			if (contestantReader.line() != standardOutputReader.line()) {
				score = 0;
				result = PresentationError;
				message = tr("Presentation error on line %1").arg(contestantReader.line());
				return;
			}
			continue;
		} else {
			if (contestantLine.size() == 0 && contestantReader.eof() && ! standardOutputReader.eof()) {
				score = 0;
				result = WrongAnswer;
				message = tr(R"(On line %1, Contestant's output has less contents)")
				              .arg(standardOutputReader.line());
				return;
			}

			if (standardOutputLine.size() == 0 && ! standardOutputReader.eof() && contestantReader.eof()) {
				score = 0;
				result = OutputLimitExceeded;
				message = tr(R"(On line %1, Contestant's output has too much contents)")
				              .arg(contestantReader.line());
				return;
			}

			score = 0;
			result = WrongAnswer;
			message = tr(R"(On line %3, Read "%1" but expect "%2")")
			              .arg(contestantLine.data())
			              .arg(standardOutputLine.data())
			              .arg(contestantReader.line());
			return;
		}
	}

	score = fullScore;
	result = CorrectAnswer;
}

void CaseJudger::compareWithDiff(const QString &contestantOutput) {
	QString cmd = diffPath;
	QStringList cmdArgs =
	    (QStringList(task->getDiffArguments())
	     << QFileInfo(outputFile).absoluteFilePath().replace('/', QDir::separator()) << contestantOutput);

	if (QProcess::execute(cmd, cmdArgs) != 0) {
		score = 0;
		result = WrongAnswer;
	} else {
		score = fullScore;
		result = CorrectAnswer;
	}
}

void CaseJudger::compareRealNumbers(const QString &contestantOutput) {
	auto contestantOutputFile = openOutputFile(contestantOutput);

	if (contestantOutputFile == nullptr) {
		score = 0;
		result = FileError;
		message = tr(R"(Cannot open contestant's output file)");
		return;
	}

	auto standardOutputFile = openOutputFile(outputFile);

	if (standardOutputFile == nullptr) {
		score = 0;
		result = FileError;
		message = tr(R"(Cannot open standard output file)");
		return;
	}

	long double eps = 1;

	for (int i = 0; i < task->getRealPrecision(); i++)
		eps *= 0.1;

	long double a = NAN;
	long double b = NAN;
	int nowRow = 1;

	while (true) {
		int cnt1 = fscanf(contestantOutputFile.get(), "%Lf", &a);
		int cnt2 = fscanf(standardOutputFile.get(), "%Lf", &b);

		char temps = fgetc(standardOutputFile.get());

		if (cnt1 == 0) {
			score = 0;
			result = WrongAnswer;
			message = tr(R"(On line %1, Invalid characters in contestant's output file)").arg(nowRow);
			return;
		}

		if (cnt2 == 0) {
			score = 0;
			result = FileError;
			message = tr(R"(On line %1, Invalid characters in standard output file)").arg(nowRow);
			return;
		}

		if (cnt1 == EOF && cnt2 == EOF)
			break;

		if (cnt1 == EOF && cnt2 == 1) {
			score = 0;
			result = WrongAnswer;
			message = tr(R"(On line %1, Contestant's Output has less contents)").arg(nowRow);
			return;
		}

		if (cnt1 == 1 && cnt2 == EOF) {
			score = 0;
			result = OutputLimitExceeded;
			message = tr(R"(On line %1, Contestant's Output has too much contents)").arg(nowRow);
			return;
		}

		if (std::isnan(a) != std::isnan(b) || std::isinf(a) != std::isinf(b) ||
		    (std::abs(a - b) > eps && std::abs(a - b) > eps * std::abs(b))) {
			score = 0;
			result = WrongAnswer;
			message = tr(R"(On line %3, Read "%1" but expect "%2")")
			              .arg(a, 0, 'g', 18)
			              .arg(b, 0, 'g', 18)
			              .arg(nowRow);
			return;
		}

		if (cancellation.isCanceled())
			return;

		if (temps == '\r' || temps == '\n')
			nowRow++;
	}

	score = fullScore;
	result = CorrectAnswer;
}

auto CaseJudger::checkSpecialJudgeFiles(const QString &contestantOutput) -> bool {
	if (! QFileInfo::exists(inputFile))
		message = tr("Cannot find standard input file");
	else if (! QFileInfo::exists(contestantOutput))
		message = tr(R"(Cannot find contestant's output file)");
	else if (! QFileInfo::exists(outputFile))
		message = tr("Cannot find standard output file");
	else
		return true;

	score = 0;
	result = FileError;
	return false;
}

auto CaseJudger::waitForSpecialJudge(QProcess &judge) -> bool {
	QElapsedTimer timer;
	timer.start();
	while (judge.state() != QProcess::NotRunning) {
		const bool canceled = cancellation.isCanceled();
		if (canceled || timer.elapsed() > specialJudgeTimeLimit) {
			judge.kill();
			judge.waitForFinished(-1);
			if (! canceled) {
				score = 0;
				result = SpecialJudgeTimeLimitExceeded;
			}
			return false;
		}

		judge.waitForFinished(10);
	}
	return true;
}

void CaseJudger::specialJudge(const QString &fileName) {
	if (! checkSpecialJudgeFiles(fileName))
		return;

	const bool testlib = task->getComparisonMode() == Task::TestlibSpecialJudgeMode;
	QFile scoreFile(sandboxExternalFilePath(workingDirectory, "_score"));
	QFile messageFile;
	auto removeTempFiles = qScopeGuard([&] {
		scoreFile.remove();
		if (! testlib)
			messageFile.remove();
	});

	QProcess judge;
	judge.setProgram(Settings::dataPath() + task->getSpecialJudge());
	QStringList arguments{inputFile, fileName, outputFile};
	if (! testlib) {
		messageFile.setFileName(sandboxExternalFilePath(workingDirectory, "_message"));
		arguments << QString::number(fullScore) << scoreFile.fileName() << messageFile.fileName();
	}
	judge.setArguments(arguments);

	if (! startSpecialJudge(judge, testlib ? scoreFile.fileName() : QString())) {
		score = 0;
		result = InvalidSpecialJudge;
		return;
	}
	if (! waitForSpecialJudge(judge))
		return;

	// Testlib also uses nonzero exit codes for valid verdicts.
	if (! testlib && judge.exitCode() != 0) {
		score = 0;
		result = SpecialJudgeRunTimeError;
		return;
	}

	if (! scoreFile.open(QFile::ReadOnly)) {
		score = 0;
		result = InvalidSpecialJudge;
		return;
	}

	QTextStream scoreStream(&scoreFile);
	if (testlib) {
		message = scoreStream.readAll();
		score = testlibScore(message, fullScore);
	} else {
		scoreStream >> score;
	}

	if (scoreStream.status() == QTextStream::ReadCorruptData || score < 0) {
		score = 0;
		result = InvalidSpecialJudge;
		return;
	}

	if (! testlib && messageFile.open(QFile::ReadOnly)) {
		QTextStream messageStream(&messageFile);
		message = messageStream.readAll();
	}

	result = specialJudgeResult(score, fullScore);
}

void CaseJudger::judgeOutput(const QString &fileName) {
	switch (task->getComparisonMode()) {
		case Task::LineByLineMode:
			compareLineByLine(fileName);
			break;

		case Task::IgnoreSpacesMode:
			compareIgnoreSpaces(fileName);
			break;

		case Task::ExternalToolMode:
			compareWithDiff(fileName);
			break;

		case Task::RealNumberMode:
			compareRealNumbers(fileName);
			break;

		case Task::LemonSpecialJudgeMode:
		case Task::TestlibSpecialJudgeMode:
			specialJudge(fileName);
			break;
	}
}

void CaseJudger::judgeTraditionalTask() {
	if (! QFileInfo::exists(inputFile)) {
		score = 0;
		result = FileError;
		message = tr("Cannot find standard input file");
		return;
	}

	if (! task->getStandardInputCheck()) {
		if (! QFile::copy(inputFile, workingDirectory + task->getInputFileName())) {
			score = 0;
			result = FileError;
			message = tr("Cannot copy standard input file");
			return;
		}
	}

	const QString contestantOutput =
	    workingDirectory +
	    (task->getStandardOutputCheck() ? QStringLiteral("_tmpout") : task->getOutputFileName());
	auto cleanupTempFiles = qScopeGuard([&] {
		if (! task->getStandardInputCheck()) {
			QFile::remove(workingDirectory + task->getInputFileName());
		}

		QFile::remove(contestantOutput);
		QFile::remove(workingDirectory + "_tmperr");
	});

	ProcessRunnerConfig cfg{
	    .executableFile = executableFile,
	    .arguments = arguments,
	    .workingDirectory = workingDirectory,
	    .inputFile = inputFile,
	    .environment = environment,
	    .timeLimit = timeLimit,
	    .rawTimeLimit = rawTimeLimit,
	    .memoryLimit = memoryLimit,
	    .rawMemoryLimit = rawMemoryLimit,
	    .extraTimeRatio = extraTimeRatio,
	    .standardInputCheck = task->getStandardInputCheck(),
	    .standardOutputCheck = task->getStandardOutputCheck(),
	    .inputFileName = task->getInputFileName(),
	    .outputFileName = task->getOutputFileName(),
	    .interpreterAsWatcher = interpreterAsWatcher,
	    .sandboxSettings = sandboxSettings,
	    .runtimeExecutable = runtimeExecutable,
	    .runtimeEnvironment = runtimeEnvironment,
	    .sandboxSession = sandboxSession,
	};

	auto processRunner = ProcessRunner::create(cfg, cancellation);
	auto runResult = processRunner->run();
	result = runResult.result;
	score = runResult.score;
	timeUsed = runResult.timeUsed;
	memoryUsed = runResult.memoryUsed;
	message = runResult.message;

	if (timeUsed > timeLimit) {
		if (score > 0 &&
		    (timeUsed <= timeLimit * (1 + extraTimeRatio) || timeUsed <= timeLimit + 1000 * extraTimeRatio)) {
			needRejudge = true;
		}
		score = 0;
		result = TimeLimitExceeded;
		message = "";
	}

	if (cancellation.isCanceled())
		return;

	if (result != CorrectAnswer)
		return;

	judgeOutput(contestantOutput);
}

void CaseJudger::run() {
	if (cancellation.isCanceled())
		return;

	++judgedTimes;
	needRejudge = false;

	switch (task->getTaskType()) {
		case Task::Interaction: // treat interaction task as traditional task
			[[fallthrough]];
		case Task::Traditional:
			[[fallthrough]];
		case Task::Communication:
			[[fallthrough]];
		case Task::CommunicationExec:
			judgeTraditionalTask();
			break;

		case Task::AnswersOnly:
			judgeOutput(answerFile);
			break;
	}
}
