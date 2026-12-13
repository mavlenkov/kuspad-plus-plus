// Valid Linux shared object without the Notepad++ plugin entry point.
// The import regression uses it to prove that an ELF header alone is not
// treated as plugin compatibility.

extern "C" int qaLibraryVersion()
{
	return 1;
}
