#pragma once

// The error-side decisions of Find All in opened documents, extracted as pure
// functions so the regression harness exercises the exact production logic
// without any fault-injection hook inside the shipped program.

#include <QByteArrayView>
#include <QVector>

namespace NppFindAllError {

// finishFilesSearch/putFindResult of the original run only for the invalid
// regular expression (Notepad_plus.cpp:2473-2484): that error is a user input
// problem reported through FSNotFound, and the zero/partial group belongs in
// the panel. Every other failure — engine errors, the read failures of the
// file scans — rolls the partial group back instead: no false header, no
// hiding of the dialog for a scan that never completed.
inline bool keepsGroup(const char *statusId)
{
	return statusId && QByteArrayView(statusId) == "find-status-invalid-re";
}

struct ScanEntry
{
	bool mainMember = false; // any page of the document lives in the main view
	bool empty = true;       // zero-length document scans without compiling the regex
};

// nbUniqueBuffers of the original error path (Notepad_plus.cpp:2441): every
// tab of the main view is counted upfront — even ones never reached — while a
// unique document of the other view joins the count only after a scan that
// completed before the error. The original always scans the main view first,
// so an invalid regex breaks the scan at the first non-empty document: when
// any main document is non-empty no other-view document is ever reached, and
// only the empty ones ahead of the first non-empty other-view document count.
// The computation is purely logical — the result order of successful searches
// is untouched and nothing is scanned twice.
inline int openedFilesErrorCount(int mainViewTabs, const QVector<ScanEntry> &uniqueDocs)
{
	for (const ScanEntry &entry : uniqueDocs)
		if (entry.mainMember && !entry.empty)
			return mainViewTabs;
	int count = mainViewTabs;
	for (const ScanEntry &entry : uniqueDocs)
	{
		if (entry.mainMember)
			continue;
		if (!entry.empty)
			break;
		++count;
	}
	return count;
}

}
