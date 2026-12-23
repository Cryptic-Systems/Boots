package com.crypticsystems.boots;

import android.util.AtomicFile;
import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;

/** App-private, bounded atomic persistence for minimized squad peer lifecycle state. */
final class PeerStateStore {
    static final int MAX_ARCHIVE_BYTES = 284;
    private static final int MIN_ARCHIVE_BYTES = 12;

    interface NativeCodec {
        boolean initializeEmpty();
        boolean restore(byte[] archive);
        byte[] export();
    }

    private final AtomicFile file;

    PeerStateStore(File directory) {
        file = new AtomicFile(new File(directory, "squad-peer-state-v1.bin"));
    }

    /**
     * Returns false on any existing-file read/validation failure. In that case
     * native state remains untouched and callers must keep squad admission off.
     */
    boolean restoreOrInitialize(NativeCodec codec) {
        File base = file.getBaseFile();
        File backup = new File(base.getPath() + ".bak");
        if (!base.exists() && !backup.exists()) {
            if (!codec.initializeEmpty()) return false;
            return save(codec);
        }

        try (FileInputStream input = file.openRead();
             ByteArrayOutputStream output = new ByteArrayOutputStream()) {
            byte[] buffer = new byte[64];
            int total = 0;
            int count;
            while ((count = input.read(buffer)) != -1) {
                total += count;
                if (total > MAX_ARCHIVE_BYTES) return false;
                output.write(buffer, 0, count);
            }
            byte[] archive = output.toByteArray();
            if (archive.length < MIN_ARCHIVE_BYTES || archive.length > MAX_ARCHIVE_BYTES)
                return false;
            return codec.restore(archive);
        } catch (IOException | RuntimeException failure) {
            return false;
        }
    }

    /** Saves only after the native codec has produced a complete bounded archive. */
    boolean save(NativeCodec codec) {
        byte[] archive = codec.export();
        if (archive == null || archive.length < MIN_ARCHIVE_BYTES ||
                archive.length > MAX_ARCHIVE_BYTES) return false;
        FileOutputStream output = null;
        try {
            output = file.startWrite();
            output.write(archive);
            output.flush();
            file.finishWrite(output);
            return true;
        } catch (IOException | RuntimeException failure) {
            if (output != null) {
                try { file.failWrite(output); }
                catch (RuntimeException ignored) { /* Keep the adapter fail-closed. */ }
            }
            return false;
        }
    }
}
