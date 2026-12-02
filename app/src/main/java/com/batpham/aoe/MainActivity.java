package com.batpham.aoe;

import android.app.AlertDialog;
import android.content.Intent;
import android.database.Cursor;
import android.net.Uri;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.provider.DocumentsContract;
import android.widget.Toast;

import org.libsdl.app.SDLActivity;

import java.io.File;
import java.io.RandomAccessFile;
import java.io.IOException;
import java.io.FileOutputStream;
import java.io.InputStream;
import java.util.Locale;
import java.util.zip.ZipInputStream;
import java.util.zip.ZipEntry;

/** SDL2 game surface plus a scoped folder importer for the user's own game data. */
public final class MainActivity extends SDLActivity {
    private static final int REQUEST_GAME_FOLDER = 7101;
    private static final int REQUEST_GAME_ZIP = 7102;
    private static final String PREF_IMPORTED = "imported";
    private static final long MAX_IMPORT_BYTES = 512L * 1024L * 1024L;
    private static volatile long copiedBytes;
    private static volatile int copiedFiles;
    private static final java.util.concurrent.atomic.AtomicBoolean importing = new java.util.concurrent.atomic.AtomicBoolean();

    private static native void nativeGameDataImported(String path);

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        new Handler(Looper.getMainLooper()).postDelayed(() -> {
            if (getPreferences(MODE_PRIVATE).getBoolean(PREF_IMPORTED, false) && hasArchives(new File(getFilesDir(), "game_data"))) {
                nativeGameDataImported(new File(getFilesDir(), "game_data").getAbsolutePath());
            } else {
                new AlertDialog.Builder(this)
                    .setTitle("Nhập dữ liệu Age of Empires")
                    .setMessage("Chọn trực tiếp file aoe1.zip hoặc thư mục game đã giải nén. Chỉ cần nhập một lần.")
                    .setPositiveButton("Chọn ZIP", (dialog, which) -> chooseZip())
                    .setNeutralButton("Chọn thư mục", (dialog, which) -> chooseGameFolder())
                    .setNegativeButton("Để sau", (dialog, which) -> dialog.dismiss())
                    .setCancelable(true)
                    .show();
            }
        }, 1200);
    }

    private void chooseZip() {
        Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT);
        intent.setType("*/*");
        intent.addCategory(Intent.CATEGORY_OPENABLE);
        startActivityForResult(intent, REQUEST_GAME_ZIP);
    }

    private boolean importZip(Uri uri, File destination) {
        try (InputStream raw = getContentResolver().openInputStream(uri)) {
            if(raw == null) return false;
            try(ZipInputStream zip = new ZipInputStream(raw)) {
                ZipEntry entry;
                byte[] buffer = new byte[65536];
                int entries=0;
                String prefix=destination.getCanonicalPath()+File.separator;
                while((entry=zip.getNextEntry())!=null) {
                    if(++entries>10000) return false;
                    File out=new File(destination,entry.getName().replace('\\','/'));
                    if(!out.getCanonicalPath().startsWith(prefix)) return false;
                    boolean keep=!entry.isDirectory() && isGameFile(out.getName());
                    if(keep && !out.getParentFile().isDirectory() && !out.getParentFile().mkdirs()) return false;
                    try(FileOutputStream stream=keep?new FileOutputStream(out):null) {
                        int n;
                        while((n=zip.read(buffer))!=-1) {
                            copiedBytes+=n;
                            if(copiedBytes>MAX_IMPORT_BYTES)return false;
                            if(stream!=null)stream.write(buffer,0,n);
                        }
                    }
                    if(keep)copiedFiles++;
                    zip.closeEntry();
                }
            }
            return true;
        } catch(Exception e){return false;}
    }

    private void chooseGameFolder() {
        Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE);
        intent.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION
                | Intent.FLAG_GRANT_PERSISTABLE_URI_PERMISSION);
        startActivityForResult(intent, REQUEST_GAME_FOLDER);
    }

    @Override
    protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        super.onActivityResult(requestCode, resultCode, data);
        if ((requestCode != REQUEST_GAME_FOLDER && requestCode != REQUEST_GAME_ZIP) || resultCode != RESULT_OK
                || data == null || data.getData() == null) return;
        Uri treeUri = data.getData();
        try {
            getContentResolver().takePersistableUriPermission(
                treeUri, Intent.FLAG_GRANT_READ_URI_PERMISSION);
        } catch (SecurityException ignored) { }

        if (!importing.compareAndSet(false, true)) return;
        Toast.makeText(this, "Importing game data…", Toast.LENGTH_SHORT).show();
        new Thread(() -> {
            File destination = new File(getFilesDir(), "game_data");
            File staging = new File(getFilesDir(), "game_data_pending");
            File backup = new File(getFilesDir(), "game_data_backup");
            copiedBytes = 0;
            copiedFiles = 0;
            boolean success = false;
            try {
                if (!destination.exists() && backup.exists() && !backup.renameTo(destination)) throw new IllegalStateException("Cannot restore game data");
                if (deleteTree(staging) && staging.mkdirs()) {
                    boolean copied = requestCode == REQUEST_GAME_ZIP ? importZip(treeUri, staging) : copyDirectory(treeUri, DocumentsContract.getTreeDocumentId(treeUri), staging, 0);
                    if (copied && copiedFiles > 0 && hasArchives(staging) && deleteTree(backup)) {
                        if (!destination.exists() || destination.renameTo(backup)) {
                            success = staging.renameTo(destination);
                            if (!success && backup.exists()) backup.renameTo(destination);
                            if (success) deleteTree(backup);
                        }
                    }
                }
            } catch (Exception ignored) {
                success = false;
            } finally {
                deleteTree(staging);
                importing.set(false);
            }
            final boolean ok = success;
            final int count = copiedFiles;
            runOnUiThread(() -> {
                if (ok && count > 0 && hasArchives(destination)) {
                    getPreferences(MODE_PRIVATE).edit().putBoolean(PREF_IMPORTED, true).apply();
                    nativeGameDataImported(destination.getAbsolutePath());
                    Toast.makeText(this, "Đã nhập " + count + " tệp dữ liệu game.", Toast.LENGTH_LONG).show();
                } else {
                    Toast.makeText(this, "Không tìm thấy dữ liệu hợp lệ. Hãy chọn ZIP hoặc thư mục chứa data và data2.", Toast.LENGTH_LONG).show();
                }
            });
        }, "aoe-game-data-import").start();
    }

    private static boolean deleteTree(File file) {
        if (!file.exists()) return true;
        if (file.isDirectory()) {
            File[] children = file.listFiles();
            if (children == null) return false;
            for (File child : children) if (!deleteTree(child)) return false;
        }
        return file.delete();
    }

    private boolean copyDirectory(Uri treeUri, String documentId, File target, int depth) {
        if (depth > 12 || (!target.exists() && !target.mkdirs())) return false;
        Uri children = DocumentsContract.buildChildDocumentsUriUsingTree(treeUri, documentId);
        String[] columns = {
            DocumentsContract.Document.COLUMN_DOCUMENT_ID,
            DocumentsContract.Document.COLUMN_DISPLAY_NAME,
            DocumentsContract.Document.COLUMN_MIME_TYPE
        };
        try (Cursor cursor = getContentResolver().query(children, columns, null, null, null)) {
            if (cursor == null) return false;
            while (cursor.moveToNext()) {
                String id = cursor.getString(0);
                String name = cursor.getString(1);
                String mime = cursor.getString(2);
                if (name == null || name.equals(".") || name.equals("..")) continue;
                name = name.replace("/", "_").replace("\\", "_");
                Uri childUri = DocumentsContract.buildDocumentUriUsingTree(treeUri, id);
                if (DocumentsContract.Document.MIME_TYPE_DIR.equals(mime)) {
                    if (!copyDirectory(treeUri, id, new File(target, name), depth + 1)) return false;
                } else if (isGameFile(name)) {
                    File output = new File(target, name);
                    try (InputStream input = getContentResolver().openInputStream(childUri);
                         FileOutputStream stream = new FileOutputStream(output)) {
                        if (input == null) return false;
                        byte[] buffer = new byte[64 * 1024];
                        int n;
                        while ((n = input.read(buffer)) != -1) {
                            copiedBytes += n;
                            if (copiedBytes > MAX_IMPORT_BYTES) return false;
                            stream.write(buffer, 0, n);
                        }
                        copiedFiles++;
                    } catch (Exception ignored) {
                        output.delete();
                        return false;
                    }
                }
            }
            return true;
        } catch (Exception e) {
            return false;
        }
    }

    private static boolean hasArchives(File folder) {
        return archiveFlags(folder, 0) == 3;
    }

    // Base and expansion archives may be stored in separate directories.
    private static int archiveFlags(File folder, int depth) {
        if (depth > 32) return 0;
        File[] files = folder.listFiles();
        if (files == null) return 0;
        int flags = 0;
        for (File f : files) {
            if (f.isDirectory()) flags |= archiveFlags(f, depth + 1);
            else if (f.isFile() && (f.getName().equalsIgnoreCase("graphics.drs") || f.getName().equalsIgnoreCase("interfac.drs")) && validDrs(f)) {
                if (f.getName().equalsIgnoreCase("graphics.drs")) flags |= 1;
                if (f.getName().equalsIgnoreCase("interfac.drs")) flags |= 2;
            }
            if (flags == 3) return flags;
        }
        return flags;
    }

    private static long readU32LE(RandomAccessFile in) throws IOException {
        return Integer.toUnsignedLong(Integer.reverseBytes(in.readInt()));
    }

    // Classic DRS directory layout shared with tools/aoe_drs_tool.py.
    // Validate offsets without loading proprietary resource payloads into memory.
    private static boolean validDrs(File file) {
        try (RandomAccessFile in = new RandomAccessFile(file, "r")) {
            long length = in.length();
            if (length < 64) return false;
            in.seek(56);
            long tables = readU32LE(in);
            long first = readU32LE(in);
            if (tables == 0 || tables > 4096 || first > length
                    || 64 + tables * 12 > length) return false;
            long total = 0;
            for (long t = 0; t < tables; t++) {
                in.seek(64 + t * 12 + 4);
                long offset = readU32LE(in);
                long count = readU32LE(in);
                if (offset > length || count > (length - offset) / 12
                        || count > 10000000 - total) return false;
                total += count;
                in.seek(offset);
                for (long j = 0; j < count; j++) {
                    readU32LE(in); // resource ID
                    long start = readU32LE(in);
                    long size = readU32LE(in);
                    if (start > length || size > length - start) return false;
                }
            }
            return total > 0;
        } catch (IOException e) {
            return false;
        }
    }

    private static boolean isGameFile(String name) {
        String lower = name.toLowerCase(Locale.ROOT);
        return lower.endsWith(".drs") || lower.endsWith(".dat")
                || lower.endsWith(".cpx") || lower.endsWith(".scn") || lower.endsWith(".scx")
                || lower.endsWith(".ai") || lower.endsWith(".per")
                || lower.endsWith(".wav") || lower.endsWith(".mid") || lower.endsWith(".midi")
                || lower.endsWith(".mp3") || lower.endsWith(".ogg")
                || lower.equals("sprites.txt");
    }
}
