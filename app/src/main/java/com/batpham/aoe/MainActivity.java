package com.batpham.aoe;

import android.app.Activity;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.RectF;
import android.os.Bundle;
import android.view.View;

public final class MainActivity extends Activity {
    static {
        System.loadLibrary("aoe-native");
    }

    private static native String nativeEngineStatus();

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        getWindow().getDecorView().setSystemUiVisibility(
                View.SYSTEM_UI_FLAG_FULLSCREEN
                        | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION
                        | View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY
                        | View.SYSTEM_UI_FLAG_LAYOUT_STABLE
                        | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION
                        | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN);
        setContentView(new BootstrapView(this, nativeEngineStatus()));
    }

    private static final class BootstrapView extends View {
        private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
        private final String engineStatus;

        BootstrapView(Activity activity, String status) {
            super(activity);
            engineStatus = status;
            setFocusable(true);
        }

        @Override
        protected void onDraw(Canvas canvas) {
            super.onDraw(canvas);
            float density = getResources().getDisplayMetrics().density;
            float w = getWidth();
            float h = getHeight();

            canvas.drawColor(0xFF171A18);
            paint.setColor(0xFF252B25);
            canvas.drawRoundRect(new RectF(w * .045f, h * .09f, w * .955f, h * .91f),
                    22 * density, 22 * density, paint);

            paint.setColor(0xFFB99A5B);
            paint.setTextSize(13 * density);
            canvas.drawText("CLASSIC REAL-TIME STRATEGY • ANDROID PROJECT", w * .09f, h * .23f, paint);

            paint.setColor(0xFFF1E7CF);
            paint.setTextSize(34 * density);
            paint.setFakeBoldText(true);
            canvas.drawText("AGE OF EMPIRES", w * .09f, h * .37f, paint);
            paint.setTextSize(17 * density);
            paint.setFakeBoldText(false);
            canvas.drawText("Android native edition", w * .09f, h * .43f, paint);

            paint.setColor(0xFF3A493B);
            canvas.drawRoundRect(new RectF(w * .09f, h * .51f, w * .91f, h * .75f),
                    12 * density, 12 * density, paint);
            paint.setColor(0xFFB9D0A8);
            paint.setTextSize(15 * density);
            paint.setFakeBoldText(true);
            canvas.drawText("DEVELOPMENT BUILD  •  0.1.0", w * .12f, h * .57f, paint);
            paint.setFakeBoldText(false);
            paint.setColor(0xFFE0E3D8);
            paint.setTextSize(12 * density);
            canvas.drawText("Android app + native C++ bridge initialized.", w * .12f, h * .63f, paint);
            canvas.drawText("The original game engine is not integrated yet.", w * .12f, h * .68f, paint);
            paint.setColor(0xFFB9D0A8);
            paint.setTextSize(10 * density);
            canvas.drawText(engineStatus, w * .12f, h * .72f, paint);

            paint.setColor(0xFFB99A5B);
            paint.setTextSize(10 * density);
            canvas.drawText("NEXT: SDL2 / OPENGL ES PORT AND GAME DATA LOADER", w * .09f, h * .81f, paint);
        }
    }
}
