/*
 * SPDX-FileCopyrightText: 2011-2018 Project Lemon, Zhipeng Jia
 * SPDX-FileCopyrightText: 2018-2019 Project LemonPlus, Dust1404
 * SPDX-FileCopyrightText: 2019-2022 Project LemonLime
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 */

#include "opencontestwidget.h"
#include "ui_opencontestwidget.h"
//
#include "core/contest.h"
//
#include <QByteArrayView>
#include <QFileDialog>
#include <QJsonDocument>

namespace {
	bool readContestTitle(QFile &file, QString &title) {
		char firstChar = 0;
		file.peek(&firstChar, 1);
		// Don't support RFC 7159, but support RFC 4627
		if (firstChar == '[' || firstChar == '{') {
			QJsonParseError parseError;
			const QJsonObject inObj(QJsonDocument::fromJson(file.readAll(), &parseError).object());
			if (parseError.error != 0)
				return false;
			title = inObj["contestTitle"].toString();
			return true;
		}
		QDataStream stream(&file);
		unsigned checkNumber = 0;
		stream >> checkNumber;
		if (checkNumber != unsigned(MagicNumber))
			return false;
		quint16 checksum = 0;
		int len = 0;
		stream >> checksum >> len;
		QByteArray raw(len, Qt::Uninitialized);
		stream.readRawData(raw.data(), len);
		if (qChecksum(QByteArrayView(raw.constData(), static_cast<uint>(len))) != checksum)
			return false;
		QDataStream in(qUncompress(raw));
		in >> title;
		return true;
	}
} // namespace

OpenContestWidget::OpenContestWidget(QWidget *parent) : QWidget(parent), ui(new Ui::OpenContestWidget) {
	ui->setupUi(this);
	connect(ui->recentContest, &QTableWidget::itemSelectionChanged, this,
	        &OpenContestWidget::selectionChanged);
	connect(ui->recentContest, &QTableWidget::cellDoubleClicked, this, &OpenContestWidget::rowDoubleClicked);
	connect(ui->addButton, &QToolButton::clicked, this, &OpenContestWidget::addContest);
	connect(ui->deleteButton, &QToolButton::clicked, this, &OpenContestWidget::deleteContest);
	connect(ui->recentContest, &QTableWidget::currentCellChanged, this,
	        &OpenContestWidget::currentRowChanged);
}

OpenContestWidget::~OpenContestWidget() { delete ui; }

void OpenContestWidget::setRecentContest(const QStringList &list) {
	recentContest = list;
	refreshContestList();
}

void OpenContestWidget::refreshContestList() {
	ui->recentContest->setRowCount(0);

	for (int i = 0; i < recentContest.size();) {
		QFile file(recentContest[i]);

		if (! file.open(QFile::ReadOnly)) {
			recentContest.removeAt(i);
			continue;
		}
		QString title;
		if (! readContestTitle(file, title)) {
			recentContest.removeAt(i);
			continue;
		}
		ui->recentContest->setRowCount(i + 1);
		ui->recentContest->setItem(i, 0, new QTableWidgetItem(title));
		ui->recentContest->setItem(i, 1, new QTableWidgetItem(recentContest[i]));
		ui->recentContest->item(i, 0)->setTextAlignment(Qt::AlignCenter);
		i++;
	}

	QHeaderView *header = ui->recentContest->horizontalHeader();
	header->setSectionResizeMode(QHeaderView::ResizeToContents);
}

void OpenContestWidget::addContest() {
	QString fileName = QFileDialog::getOpenFileName(this, tr("Add Contest"), QDir::homePath(),
	                                                tr("Lemon contest data file (*.cdf)"));

	if (fileName.isEmpty())
		return;

	fileName = fileName.replace('/', QDir::separator());
	QFile file(fileName);

	if (! file.open(QFile::ReadOnly)) {
		QMessageBox::warning(this, tr("Error"), tr("Cannot open selected file"), QMessageBox::Close);
		return;
	}

	QString title;
	if (! readContestTitle(file, title)) {
		QMessageBox::warning(this, tr("Error"), tr("Broken contest data file"), QMessageBox::Close);
		return;
	}
	recentContest.prepend(fileName);
	refreshContestList();
}

void OpenContestWidget::deleteContest() {
	int index = ui->recentContest->currentRow();
	recentContest.removeAt(index);
	refreshContestList();
}

void OpenContestWidget::currentRowChanged() {
	ui->deleteButton->setEnabled(ui->recentContest->currentRow() != -1);
}

auto OpenContestWidget::getRecentContest() const -> const QStringList & { return recentContest; }

auto OpenContestWidget::getCurrentRow() const -> int { return ui->recentContest->currentRow(); }
