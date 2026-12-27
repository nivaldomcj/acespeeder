package com.nivaldomcj.acespeeder.tests;

import android.os.Process;
import android.system.ErrnoException;
import android.system.Os;

import org.libsdl.app.SDLActivity;

import java.io.File;
import java.io.IOException;
import java.nio.file.Files;

/** Runs the tests where pictures can be drawn (scripts/run/android.sh). */
public class TestActivity extends SDLActivity {
    @Override
    protected String[] getLibraries() {
        return new String[] {"main"};
    }

    @Override
    protected String getMainFunction() {
        return "main";
    }

    @Override
    protected void main() {
        try {
            // Where scripts/run/android.sh puts the files of the tests, and
            // where they may put their own.
            Os.setenv("ACE_TEST_FILES", getFilesDir().getPath(), true);
            Os.setenv("TMPDIR", getCacheDir().getPath(), true);
            int result = nativeRunMain(getMainSharedObject(), getMainFunction(), getArguments());
            File file = new File(getFilesDir(), "result.txt");
            Files.write(file.toPath(), String.valueOf(result).getBytes());
        } catch (ErrnoException | IOException error) {
            throw new IllegalStateException(error);
        }
        // Android would keep the process: its end tells that the tests are over.
        Process.killProcess(Process.myPid());
    }

    @Override
    protected String[] getArguments() {
        String[] arguments = getIntent().getStringArrayExtra("arguments");
        return arguments != null ? arguments : new String[0];
    }
}
