// SPDX-License-Identifier: GPL-3.0-or-later
package org.mmodern.game;

import android.content.ActivityNotFoundException;
import android.content.Intent;
import android.content.pm.ApplicationInfo;
import android.database.Cursor;
import android.net.Uri;
import android.os.ParcelFileDescriptor;
import android.provider.DocumentsContract;
import android.provider.DocumentsContract.Document;
import java.util.ArrayList;
import org.libsdl.app.SDLActivity;

/** SDL's activity, plus the folder the player chooses for the game files. */
public final class GameActivity extends SDLActivity {
    private static final int CHOOSE_FOLDER = 1290;
    // The picker's answer until the game takes it; empty when nothing was chosen.
    private String chosenFolder;

    // The game keeps per-process state; a later launch starts a new process.
    @Override protected void onDestroy() {
        super.onDestroy();
        if (isFinishing()) System.exit(0);
    }

    // For tests, in debug builds only: am start ... --esa args --load-game,<folder>,<save>
    @Override protected String[] getArguments() {
        String[] arguments = null;
        if ((getApplicationInfo().flags & ApplicationInfo.FLAG_DEBUGGABLE) != 0 && getIntent() != null)
            arguments = getIntent().getStringArrayExtra("args");
        return arguments != null ? arguments : new String[0];
    }

    /** Called by the game (XeenAndroid.cpp), from its own thread, as the next three. */
    public void chooseFolder() {
        runOnUiThread(() -> {
            try {
                startActivityForResult(new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE), CHOOSE_FOLDER);
            } catch (ActivityNotFoundException error) {
                answer("");
            }
        });
    }

    public synchronized String takeChosenFolder() {
        String result = chosenFolder;
        chosenFolder = null;
        return result;
    }

    private synchronized void answer(String folder) {
        chosenFolder = folder;
    }

    @Override protected void onActivityResult(int request, int result, Intent data) {
        super.onActivityResult(request, result, data);
        if (request != CHOOSE_FOLDER) return;
        answer(result == RESULT_OK && data != null && data.getData() != null ? data.getData().toString() : "");
    }

    /** Name, document, size (-1 when unknown) and "1" for a folder, of each entry. */
    public String[] listFolder(String tree, String document) {
        Uri root = Uri.parse(tree);
        String id = document.isEmpty() ? DocumentsContract.getTreeDocumentId(root) : document;
        ArrayList<String> rows = new ArrayList<>();
        try (Cursor cursor = getContentResolver().query(
                DocumentsContract.buildChildDocumentsUriUsingTree(root, id),
                new String[] {Document.COLUMN_DISPLAY_NAME, Document.COLUMN_DOCUMENT_ID,
                    Document.COLUMN_SIZE, Document.COLUMN_MIME_TYPE}, null, null, null)) {
            if (cursor == null) return null;
            while (cursor.moveToNext()) {
                String name = cursor.getString(0);
                rows.add(name != null ? name : "");
                rows.add(cursor.getString(1));
                rows.add(Long.toString(cursor.isNull(2) ? -1 : cursor.getLong(2)));
                rows.add(Document.MIME_TYPE_DIR.equals(cursor.getString(3)) ? "1" : "0");
            }
        }
        return rows.toArray(new String[0]);
    }

    /** A descriptor that the game closes. */
    public int openDocument(String tree, String document) throws java.io.IOException {
        Uri uri = DocumentsContract.buildDocumentUriUsingTree(Uri.parse(tree), document);
        try (ParcelFileDescriptor file = getContentResolver().openFileDescriptor(uri, "r")) {
            return file != null ? file.detachFd() : -1;
        }
    }
}
