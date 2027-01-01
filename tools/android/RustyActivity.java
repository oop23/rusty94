package org.rusty.westernreboot;

import org.libsdl.app.SDLActivity;

/** SDL's activity with our library; the process ends with the game, so the next start is a clean one. */
public class RustyActivity extends SDLActivity {
    @Override
    protected String[] getLibraries() {
        return new String[] { "SDL2", "main" };
    }

    @Override
    protected void onDestroy() {
        final boolean over = isFinishing();
        super.onDestroy();
        if (over) System.exit(0);
    }
}
