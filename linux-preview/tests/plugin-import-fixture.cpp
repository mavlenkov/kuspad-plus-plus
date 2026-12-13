// Harmless native plugin fixture for the plugin import regression test.
// Its constructor appends one line to NPP_IMPORT_FIXTURE_MARK when the host
// actually dlopens the module; importing must never produce that line.

#include "../plugin-api.h"

#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

namespace {

const NppPluginHostV1 *host = nullptr;
void *hostUser = nullptr;

void constructorMarker() __attribute__((constructor));
void constructorMarker()
{
	const char *path = getenv("NPP_IMPORT_FIXTURE_MARK");
	if (!path || !*path)
		return;
	const int fd = open(path, O_WRONLY | O_CREAT | O_APPEND | O_CLOEXEC, 0600);
	if (fd < 0)
		return;
	static const char line[] = "constructor\n";
	const ssize_t unused = write(fd, line, sizeof line - 1);
	(void)unused;
	close(fd);
}

void writeProof(void *)
{
	static const char proof[] = "imported proof\n";
	host->replaceDocument(hostUser, proof, static_cast<intptr_t>(sizeof proof - 1));
}

} // namespace

extern "C" int nppPluginEntry(const NppPluginHostV1 *interface, void *user)
{
	if (!interface || !interface->addCommand || !interface->replaceDocument)
		return 1;
	host = interface;
	hostUser = user;
	interface->addCommand(user, "Import Fixture", "Write proof", nullptr, writeProof, nullptr);
	return 0;
}
