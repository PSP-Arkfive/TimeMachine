#ifndef TM_INSTALL_ERROR_H
#define TM_INSTALL_ERROR_H

/*
 * The installer runs on a worker thread while the main thread keeps drawing
 * VLF frames. A modal VLF dialog from the worker fights over the GU and
 * hangs, so errors are recorded and shown by OnInstallFinish instead.
 */
void SetInstallError(const char *message);

#define vlfGuiMessageDialog(message, flags) SetInstallError(message)

#endif
