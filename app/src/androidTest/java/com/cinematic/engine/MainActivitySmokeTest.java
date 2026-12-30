package com.cinematic.engine;

import android.app.Activity;
import android.content.Intent;
import android.content.pm.ActivityInfo;

import androidx.test.ext.junit.runners.AndroidJUnit4;
import androidx.test.platform.app.InstrumentationRegistry;

import org.junit.Test;
import org.junit.runner.RunWith;

import static org.junit.Assert.assertEquals;
import static org.junit.Assert.assertNotNull;

@RunWith(AndroidJUnit4.class)
public final class MainActivitySmokeTest {
    @Test
    public void editorLaunchesInLandscape() {
        Intent intent = new Intent(
            InstrumentationRegistry.getInstrumentation().getTargetContext(),
            MainActivity.class);
        intent.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
        Activity activity = InstrumentationRegistry.getInstrumentation().startActivitySync(intent);
        assertNotNull("MainActivity did not launch", activity);
        assertNotNull("Editor content view is missing",
            activity.findViewById(android.R.id.content));
        assertEquals("Editor must remain landscape",
            ActivityInfo.SCREEN_ORIENTATION_LANDSCAPE,
            activity.getRequestedOrientation());
        activity.finish();
    }
}
