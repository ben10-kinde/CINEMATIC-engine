package com.cinematic.engine;

import android.app.Activity;
import android.content.Intent;
import android.content.pm.ActivityInfo;
import android.test.InstrumentationTestCase;

public final class MainActivitySmokeTest extends InstrumentationTestCase {
    public void testEditorLaunchesInLandscape() {
        Intent intent = new Intent(getInstrumentation().getTargetContext(), MainActivity.class);
        intent.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
        Activity activity = getInstrumentation().startActivitySync(intent);
        assertNotNull("MainActivity did not launch", activity);
        assertNotNull("Editor content view is missing", activity.findViewById(android.R.id.content));
        assertEquals("Editor must remain landscape", ActivityInfo.SCREEN_ORIENTATION_LANDSCAPE,
            activity.getRequestedOrientation());
        activity.finish();
    }
}
