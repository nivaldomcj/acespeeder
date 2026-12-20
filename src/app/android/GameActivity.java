package com.nivaldomcj.acespeeder;

import android.content.Context;
import android.content.pm.ActivityInfo;
import android.content.res.Configuration;
import android.os.Build;
import android.view.Display;
import android.view.Surface;
import android.view.SurfaceHolder;

import org.libsdl.app.SDLActivity;
import org.libsdl.app.SDLSurface;

/** The game's one screen: SDL's, with the game and SDL in one library. */
public class GameActivity extends SDLActivity {
    @Override
    protected String[] getLibraries() {
        return new String[] {"main"};
    }

    @Override
    protected SDLSurface createSDLSurface(Context context) {
        return new SDLSurface(context) {
            @Override
            public void surfaceChanged(SurfaceHolder holder, int format, int width, int height) {
                super.surfaceChanged(holder, format, width, height);
                askForFullRate(holder.getSurface());
            }
        };
    }

    /** Android shows a game 60 pictures a second unless it asks for more. */
    private void askForFullRate(Surface surface) {
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.R || !surface.isValid()) {
            return;
        }
        Display display = getDisplay();
        Display.Mode now = display.getMode();
        float highest = now.getRefreshRate();
        for (Display.Mode mode : display.getSupportedModes()) {
            if (mode.getPhysicalWidth() == now.getPhysicalWidth()
                    && mode.getPhysicalHeight() == now.getPhysicalHeight()) {
                highest = Math.max(highest, mode.getRefreshRate());
            }
        }
        surface.setFrameRate(highest, Surface.FRAME_RATE_COMPATIBILITY_DEFAULT);
    }

    @Override
    public void setOrientationBis(int width, int height, boolean resizable, String hint) {
        chooseOrientation();
    }

    // A foldable has been opened or closed.
    @Override
    public void onConfigurationChanged(Configuration configuration) {
        super.onConfigurationChanged(configuration);
        chooseOrientation();
    }

    /** Landscape on a phone, and any way round on a tablet, as on an iPad. */
    private void chooseOrientation() {
        // What Android itself takes for a large screen.
        final int tablet = 600;
        boolean isTablet = getResources().getConfiguration().smallestScreenWidthDp >= tablet;
        setRequestedOrientation(isTablet
                ? ActivityInfo.SCREEN_ORIENTATION_FULL_USER
                : ActivityInfo.SCREEN_ORIENTATION_SENSOR_LANDSCAPE);
    }
}
