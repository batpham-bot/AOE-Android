package com.batpham.aoe;

import android.app.AlertDialog;
import android.content.Intent;
import android.database.Cursor;
import android.net.Uri;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.os.SystemClock;
import android.provider.DocumentsContract;
import android.widget.Toast;

import org.libsdl.app.SDLActivity;

import java.io.File;
import java.io.FileInputStream;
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

    private static native void nativeGameDataImported(String path, int revealLibrary);
    // Numeric values match library_ui::TransferPhase. Counters describe
    // local uncompressed bytes processed and retained files, not a percentage.
    private static native void nativeImportProgress(int phase, long bytes, int files);
    private static final int COPY=1, CHECK=2, FAILED=3, CANCELED=4;
    private long lastProgress;
    private void publishCopyProgress() {
        long now = SystemClock.elapsedRealtime();
        if (now - lastProgress >= 250) {
            lastProgress = now;
            nativeImportProgress(COPY, copiedBytes, copiedFiles);
        }
    }
    private static native void nativeMidiPreviewState(long token, int state);
    private LocalMidiPreview midiPreview;
    private boolean startupReady;
    private Uri pendingSharedZip;

    @FunctionalInterface
    private interface ImportSource {
        boolean copyTo(File destination) throws IOException;
    }

    @Override
    protected String[] getArguments() {
        if ((getApplicationInfo().flags & android.content.pm.ApplicationInfo.FLAG_DEBUGGABLE) != 0
                && getIntent().getBooleanExtra("aoe_device_test", false)) {
            return new String[]{"--aoe-device-test"};
        }
        return super.getArguments();
    }

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        midiPreview=new LocalMidiPreview(this,MainActivity::nativeMidiPreviewState);
        pendingSharedZip = sharedZipUri(getIntent());
        new Handler(Looper.getMainLooper()).postDelayed(() -> {
            startupReady = true;
            initializeGameData();
        }, 1200);
    }

    // Called by the SDL thread through JNI; playback remains on the UI thread.
    public void previewMidi(byte[] bytes,long token) {
        runOnUiThread(() -> {
            if(midiPreview!=null) midiPreview.play(bytes,token);
            else nativeMidiPreviewState(token,LocalMidiPreview.FAILED);
        });
    }
    public void stopMidiPreview(long token) {
        runOnUiThread(() -> {
            if(midiPreview!=null) midiPreview.stop(token);
        });
    }
    @Override
    protected void onResume() {
        super.onResume();
        if(midiPreview!=null) midiPreview.setForeground(true);
    }
    @Override
    protected void onPause() {
        if(midiPreview!=null) midiPreview.setForeground(false);
        super.onPause();
    }
    @Override
    protected void onStop() {
        if(midiPreview!=null) midiPreview.setForeground(false);
        super.onStop();
    }
    @Override
    protected void onDestroy() {
        if(midiPreview!=null) midiPreview.setForeground(false);
        midiPreview=null;
        super.onDestroy();
    }

    @Override
    protected void onNewIntent(Intent intent) {
        super.onNewIntent(intent);
        setIntent(intent);
        Uri uri = sharedZipUri(intent);
        if (uri == null || isFinishing() || isDestroyed()) return;
        if (importing.get()) {
            Toast.makeText(this, "Đang nạp dữ liệu.", Toast.LENGTH_SHORT).show();
            return;
        }
        pendingSharedZip = uri;
        if (startupReady) initializeGameData();
    }

    // A file manager grants access to a single ZIP; no broad storage permission.
    @SuppressWarnings("deprecation")
    private static Uri sharedZipUri(Intent intent) {
        if (intent == null) return null;
        String type = intent.getType();
        if (!"application/zip".equalsIgnoreCase(type)
                && !"application/x-zip-compressed".equalsIgnoreCase(type)) return null;
        try {
            Uri uri = null;
            if (Intent.ACTION_VIEW.equals(intent.getAction())) {
                uri = intent.getData();
            } else if (Intent.ACTION_SEND.equals(intent.getAction())) {
                Object extra = intent.getParcelableExtra(Intent.EXTRA_STREAM);
                if (extra instanceof Uri) uri = (Uri) extra;
            }
            return uri != null && "content".equalsIgnoreCase(uri.getScheme()) ? uri : null;
        } catch (RuntimeException invalidIntent) {
            return null;
        }
    }

    private void initializeGameData() {
        if (isFinishing() || isDestroyed() || importing.get()) return;
        final Uri sharedZip = pendingSharedZip;
        pendingSharedZip = null;
        File destination = new File(getFilesDir(), "game_data");
        File backup = new File(getFilesDir(), "game_data_backup");
        // Recover a completed older import after an interrupted replacement.
        if (!destination.exists() && hasArchives(backup)) backup.renameTo(destination);
        if (hasArchives(destination)) {
            // The installed files, not a preference flag, are authoritative.
            getPreferences(MODE_PRIVATE).edit().putBoolean(PREF_IMPORTED, true).apply();
            nativeGameDataImported(destination.getAbsolutePath(), sharedZip != null ? 1 : 0);
            return;
        }
        // If a rename could not be recovered, the validated backup can
        // still be inspected directly without deleting or modifying it.
        if (hasArchives(backup)) {
            nativeGameDataImported(backup.getAbsolutePath(), sharedZip != null ? 1 : 0);
            return;
        }
        // Prefer a private local ZIP if supplied; never fetch game data remotely.
        File external = getExternalFilesDir(null);
        if (external != null) {
            File externalData = new File(external, "game_data");
            if (hasArchives(externalData)) {
                nativeGameDataImported(externalData.getAbsolutePath(), sharedZip != null ? 1 : 0);
                return;
            }
        }
        // A ZIP opened/shared before entering the game uses the same validated,
        // staged importer as the manual picker. Existing valid data wins above.
        if (sharedZip != null) {
            startImport(staging -> importZip(getContentResolver().openInputStream(sharedZip), staging), true);
            return;
        }
        File zip = new File(getFilesDir(), "aoe1.zip");
        if (!zip.isFile() && external != null) zip = new File(external, "aoe1.zip");
        if (zip.isFile()) {
            final File localZip = zip;
            startImport(staging -> importZip(new FileInputStream(localZip), staging), false);
            return;
        }
        // Optional input for a separately assembled, private APK. The source
        // repository and distributed CI APK do not contain the archive.
        try {
            String[] assets = getAssets().list("");
            if (assets != null) {
                for (String name : assets) {
                    if ("game_data.zip".equals(name)) {
                        startImport(staging -> importZip(getAssets().open(name), staging), false);
                        return;
                    }
                }
            }
        } catch (IOException ignored) { }
    }

    // Explicit request from the read-only map library; never show a startup overlay.
    public void requestDataImport() {
        runOnUiThread(() -> {
            if (!isFinishing() && !isDestroyed()) showImportOptions();
        });
    }

    private void showImportOptions() {
        if (importing.get()) {
            Toast.makeText(this, "Đang nhập dữ liệu. Vui lòng chờ.", Toast.LENGTH_SHORT).show();
            return;
        }
        new AlertDialog.Builder(this)
                .setTitle("Nhập dữ liệu trò chơi")
                .setMessage("Chọn aoe1.zip hoặc thư mục dữ liệu bạn sở hữu. Tệp được lưu riêng trên thiết bị và chỉ dùng để kiểm tra/xem dữ liệu. Không cần nhập để chơi chiến thuật độc lập.")
                .setPositiveButton("Chọn ZIP", (dialog, which) -> chooseZip())
                .setNeutralButton("Chọn thư mục", (dialog, which) -> chooseGameFolder())
                .setNegativeButton("Đóng", (dialog, which) -> dialog.dismiss())
                .show();
    }

    private void chooseZip() {
        Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT);
        intent.setType("*/*");
        intent.addCategory(Intent.CATEGORY_OPENABLE);
        startActivityForResult(intent, REQUEST_GAME_ZIP);
    }

    private boolean importZip(InputStream input, File destination) {
        try (InputStream raw = input) {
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
                            publishCopyProgress();
                            if(stream!=null)stream.write(buffer,0,n);
                        }
                    }
                    if(keep){copiedFiles++;publishCopyProgress();}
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
        if (requestCode != REQUEST_GAME_FOLDER && requestCode != REQUEST_GAME_ZIP) return;
        if (resultCode != RESULT_OK || data == null || data.getData() == null) {
            if (!importing.get()) nativeImportProgress(CANCELED, 0, 0);
            return;
        }
        Uri treeUri = data.getData();
        try {
            getContentResolver().takePersistableUriPermission(
                treeUri, Intent.FLAG_GRANT_READ_URI_PERMISSION);
        } catch (SecurityException ignored) { }

        startImport(staging -> requestCode == REQUEST_GAME_ZIP
                ? importZip(getContentResolver().openInputStream(treeUri), staging)
                : copyDirectory(treeUri, DocumentsContract.getTreeDocumentId(treeUri), staging, 0), true);
    }

    private void startImport(ImportSource source, boolean manual) {
        if (!importing.compareAndSet(false, true)) return;
        copiedBytes=0;
        copiedFiles=0;
        lastProgress=0;
        nativeImportProgress(COPY, 0, 0);
        if (manual) Toast.makeText(this, "Đang sao chép dữ liệu trò chơi…", Toast.LENGTH_SHORT).show();
        new Thread(() -> {
            File destination = new File(getFilesDir(), "game_data");
            File staging = new File(getFilesDir(), "game_data_pending");
            File backup = new File(getFilesDir(), "game_data_backup");
            boolean success = false;
            try {
                if (!destination.exists() && backup.exists() && !backup.renameTo(destination)) throw new IllegalStateException("Cannot restore game data");
                if (deleteTree(staging) && staging.mkdirs()) {
                    boolean copied = source.copyTo(staging);
                    if (copied) nativeImportProgress(CHECK, copiedBytes, copiedFiles);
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
            }
            final boolean ok = success;
            final int count = copiedFiles;
            final long bytes = copiedBytes;
            runOnUiThread(() -> {
                importing.set(false);
                if (isFinishing() || isDestroyed()) return;
                if (ok && count > 0 && hasArchives(destination)) {
                    getPreferences(MODE_PRIVATE).edit().putBoolean(PREF_IMPORTED, true).apply();
                    nativeImportProgress(0, bytes, count);
                    nativeGameDataImported(destination.getAbsolutePath(), manual ? 1 : 0);
                    if (manual) Toast.makeText(this, "Đã nhập " + count + " tệp dữ liệu trò chơi.", Toast.LENGTH_LONG).show();
                } else {
                    // Preserve a previously valid data set when replacement fails.
                    File previous = hasArchives(destination) ? destination : hasArchives(backup) ? backup : null;
                    if (previous == null) {
                        File external = getExternalFilesDir(null);
                        if (external != null) {
                            File externalData = new File(external, "game_data");
                            if (hasArchives(externalData)) previous = externalData;
                        }
                    }
                    nativeGameDataImported(previous != null ? previous.getAbsolutePath() : "", manual ? 1 : 0);
                    nativeImportProgress(FAILED, bytes, count);
                    if (manual) Toast.makeText(this, "Nhập thất bại. Kiểm tra ZIP/thư mục có graphics.drs và interfac.drs hợp lệ, giới hạn 512 MiB giải nén. Dữ liệu cũ không bị thay thế nếu kiểm tra thất bại.", Toast.LENGTH_LONG).show();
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
                    if (copiedFiles >= 10000) return false;
                    File output = new File(target, name);
                    try (InputStream input = getContentResolver().openInputStream(childUri);
                         FileOutputStream stream = new FileOutputStream(output)) {
                        if (input == null) return false;
                        byte[] buffer = new byte[64 * 1024];
                        int n;
                        while ((n = input.read(buffer)) != -1) {
                            copiedBytes += n;
                            if (copiedBytes > MAX_IMPORT_BYTES) return false;
                            publishCopyProgress();
                            stream.write(buffer, 0, n);
                        }
                        copiedFiles++;
                        publishCopyProgress();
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
                || lower.endsWith(".cpn") || lower.endsWith(".cpx")
                || lower.endsWith(".scn") || lower.endsWith(".scx")
                || lower.endsWith(".ai") || lower.endsWith(".per")
                || lower.endsWith(".wav") || lower.endsWith(".mid") || lower.endsWith(".midi")
                || lower.endsWith(".mp3") || lower.endsWith(".ogg")
                || lower.equals("sprites.txt");
    }
}
