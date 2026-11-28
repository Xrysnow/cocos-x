/****************************************************************************
Copyright (c) 2010-2012 cocos2d-x.org
Copyright (c) 2013-2016 Chukong Technologies Inc.
Copyright (c) 2017-2018 Xiamen Yaji Software Co., Ltd.

http://www.cocos2d-x.org

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in
all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
THE SOFTWARE.
 ****************************************************************************/
package org.cocos.lib;

import android.content.Context;
import android.app.Activity;
import android.content.MutableContextWrapper;
import android.content.res.Resources;
import android.graphics.Color;
import android.graphics.Typeface;
import android.os.Looper;
import android.text.Editable;
import android.text.InputType;
import android.text.TextWatcher;
import android.util.Log;
import android.util.SparseArray;
import android.util.TypedValue;
import android.view.Gravity;
import android.view.KeyEvent;
import android.view.View;
import android.view.inputmethod.EditorInfo;
import android.view.inputmethod.InputMethodManager;
import android.widget.FrameLayout;
import android.widget.TextView;

import java.util.concurrent.atomic.AtomicInteger;
import java.util.concurrent.ConcurrentHashMap;


public class EditBoxHelper {
    private static final String TAG = EditBoxHelper.class.getSimpleName();
    private static volatile CocosActivity mActivity;
    private static ResizeLayout mFrameLayout;

    private static final SparseArray<CocosEditBox> mEditBoxArray = new SparseArray<>();
    private static final AtomicInteger mViewTag = new AtomicInteger();
    private static final ConcurrentHashMap<Integer, Boolean> activeTags = new ConcurrentHashMap<>();
    private static volatile long mBinding;
    private static boolean mRebinding;
    private static final CocosUiBinding uiBinding = new CocosUiBinding();
    private static float mPadding = 5.0f;
    //Call native methods
    private static native void editBoxEditingDidBegin(int index);
    public static void __editBoxEditingDidBegin(int index){
        editBoxEditingDidBegin(index);
    }

    private static native void editBoxEditingChanged(int index, String text);
    public static void __editBoxEditingChanged(int index, String text){
        editBoxEditingChanged(index, text);
    }

    private static native void editBoxEditingDidEnd(int index, String text, int action);
    public static void __editBoxEditingDidEnd(int index, String text, int action) {
        editBoxEditingDidEnd(index, text, action);
    }


    public EditBoxHelper(ResizeLayout layout) {
        if (mActivity != null) unbind(mActivity, true);
        mBinding++;
        mFrameLayout = layout;
        mActivity = (CocosActivity) layout.getContext();
        uiBinding.bind(mActivity);
        mRebinding = true;
        try {
            for (int i = 0; i < mEditBoxArray.size(); i++) {
                CocosEditBox box = mEditBoxArray.valueAt(i);
                if (box.getParent() instanceof android.view.ViewGroup)
                    ((android.view.ViewGroup) box.getParent()).removeView(box);
                ((MutableContextWrapper) box.getContext()).setBaseContext(mActivity);
                mFrameLayout.addView(box);
            }
        } finally {
            mRebinding = false;
        }
    }

    static void pause(Activity activity) {
        if (mActivity != activity) return;
        for (int i = 0; i < mEditBoxArray.size(); i++) {
            CocosEditBox box = mEditBoxArray.valueAt(i);
            if (box.hasFocus()) closeKeyboardOnUiThread(mEditBoxArray.keyAt(i));
        }
        mFrameLayout.setEnableForceDoLayout(false);
    }

    static void unbind(Activity activity, boolean retain) {
        if (mActivity != activity) return;
        uiBinding.unbind(activity);
        pause(activity);
        mBinding++;
        mRebinding = true;
        try {
            for (int i = 0; i < mEditBoxArray.size(); i++) {
                CocosEditBox box = mEditBoxArray.valueAt(i);
                box.clearFocus();
                if (box.getParent() instanceof android.view.ViewGroup)
                    ((android.view.ViewGroup) box.getParent()).removeView(box);
                ((MutableContextWrapper) box.getContext()).setBaseContext(activity.getApplicationContext());
                if (!retain) {
                    box.setOnFocusChangeListener(null);
                    box.setOnKeyListener(null);
                    box.setOnEditorActionListener(null);
                }
            }
            if (!retain) {
                mEditBoxArray.clear();
                activeTags.clear();
            }
            mActivity = null;
            mFrameLayout = null;
        } finally {
            mRebinding = false;
        }
    }

    private static boolean runOnUiThread(Runnable task) {
        return uiBinding.post(task);
    }

    private static void queueCallback(int index, boolean terminal, Runnable callback) {
        final CocosActivity activity = mActivity;
        final CocosRenderSurfaceView view = activity == null ? null : activity.getRenderSurfaceView();
        final long binding = mBinding;
        if (mRebinding || view == null || !view.isCurrentHost()) return;
        final Runnable guarded = () -> {
            if (mBinding == binding && activeTags.containsKey(index)) callback.run();
        };
        if (terminal) view.queueEvent(guarded);
        else view.queueInput(guarded);
    }

    public static int getPadding(float scaleX){
        return (int)(mPadding*scaleX);
    }

    public static int createEditBox(final int left, final int top, final int width, final int height, final float scaleX) {
        final int index = mViewTag.getAndIncrement();
        activeTags.put(index, true);
        if (!runOnUiThread(new Runnable() {
            @Override
            public void run() {
                final CocosEditBox editBox = new CocosEditBox(new MutableContextWrapper(mActivity));
                editBox.setFocusable(true);
                editBox.setFocusableInTouchMode(true);
                editBox.setInputFlag(5); //kEditBoxInputFlagLowercaseAllCharacters
                editBox.setInputMode(6); //kEditBoxInputModeSingleLine
                editBox.setReturnType(0);  //kKeyboardReturnTypeDefault
                editBox.setHintTextColor(Color.GRAY);
                //http://stackoverflow.com/questions/11236336/setvisibilityview-visible-doesnt-always-work-ideas
                editBox.setVisibility(View.GONE);
                editBox.setBackgroundColor(Color.TRANSPARENT);
                editBox.setTextColor(Color.WHITE);
                editBox.setSingleLine();
                editBox.setRenderViewScaleX(scaleX);
                editBox.setPadding(getPadding(scaleX), 0, 0, 0);


                FrameLayout.LayoutParams lParams = new FrameLayout.LayoutParams(
                        FrameLayout.LayoutParams.WRAP_CONTENT,
                        FrameLayout.LayoutParams.WRAP_CONTENT);

                lParams.leftMargin = left;
                lParams.topMargin = top;
                lParams.width = width;
                lParams.height = height;
                lParams.gravity = Gravity.TOP | Gravity.LEFT;

                mFrameLayout.addView(editBox, lParams);
                editBox.setTag(false);
                editBox.addTextChangedListener(new TextWatcher() {
                    @Override
                    public void beforeTextChanged(CharSequence s, int start, int count, int after) {
                    }

                    @Override
                    public void onTextChanged(CharSequence s, int start, int before, int count) {

                    }

                    //http://stackoverflow.com/questions/21713246/addtextchangedlistener-and-ontextchanged-are-always-called-when-android-fragment

                    @Override
                    public void afterTextChanged(final Editable s) {
                        if (!editBox.getChangedTextProgrammatically()) {
                            if ((Boolean) editBox.getTag()) {
                                final String text = s.toString();
                                queueCallback(index, false, new Runnable() {
                                    @Override
                                    public void run() {
                                        EditBoxHelper.__editBoxEditingChanged(index, text);
                                    }

                                });
                            }
                        }
                        editBox.setChangedTextProgrammatically(false);

                    }
                });


                editBox.setOnFocusChangeListener(new View.OnFocusChangeListener() {

                    @Override
                    public void onFocusChange(View v, boolean hasFocus) {
                        if (mRebinding || mActivity == null) return;
                        editBox.setTag(true);
                        editBox.setChangedTextProgrammatically(false);
                        if (hasFocus) {
                            editBox.endAction = CocosEditBox.kEndActionUnknown;
                            queueCallback(index, false, new Runnable() {
                                @Override
                                public void run() {
                                    EditBoxHelper.__editBoxEditingDidBegin(index);
                                }
                            });
                            editBox.setSelection(editBox.getText().length());
                            mFrameLayout.setEnableForceDoLayout(true);
                            mActivity.getRenderSurfaceView().setSoftKeyboardShown(true);
                            Log.d(TAG, "edit box get focus");
                        } else {
                            editBox.setVisibility(View.GONE);
                            // Note that we must to copy a string to prevent string content is modified
                            // on UI thread while 's.toString' is invoked at the same time.
                            final String text = new String(editBox.getText().toString());
                            final int action = editBox.endAction;
                            queueCallback(index, true, new Runnable() {
                                @Override
                                public void run() {
                                    EditBoxHelper.__editBoxEditingDidEnd(index, text, action);
                                }
                            });
                            mActivity.hideVirtualButton();
                            mFrameLayout.setEnableForceDoLayout(false);
                            Log.d(TAG, "edit box lose focus");
                        }
                    }
                });

                editBox.setOnKeyListener(new View.OnKeyListener() {
                    public boolean onKey(View v, int keyCode, KeyEvent event) {
                        // If the event is a key-down event on the "enter" button
                        if ((event.getAction() == KeyEvent.ACTION_DOWN) &&
                                (keyCode == KeyEvent.KEYCODE_ENTER)) {
                            //if editbox doesn't support multiline, just hide the keyboard
                            if ((editBox.getInputType() & InputType.TYPE_TEXT_FLAG_MULTI_LINE) != InputType.TYPE_TEXT_FLAG_MULTI_LINE) {
                                EditBoxHelper.closeKeyboardOnUiThread(index);
                                return true;
                            }
                        }
                        return false;
                    }
                });


                editBox.setOnEditorActionListener(new TextView.OnEditorActionListener() {
                    @Override
                    public boolean onEditorAction(TextView v, int actionId, KeyEvent event) {
                        if (actionId == EditorInfo.IME_ACTION_NEXT) {
                            editBox.endAction = CocosEditBox.kEndActionNext;
                            EditBoxHelper.closeKeyboardOnUiThread(index);
                            return true;
                        } else if (actionId == EditorInfo.IME_ACTION_DONE || actionId == EditorInfo.IME_ACTION_SEND || actionId == EditorInfo.IME_ACTION_SEARCH || actionId == EditorInfo.IME_ACTION_GO) {
                            editBox.endAction = CocosEditBox.kEndActionReturn;
                            EditBoxHelper.closeKeyboardOnUiThread(index);
                        }
                        return false;
                    }
                });

                mEditBoxArray.put(index, editBox);
            }
        })) {
            activeTags.remove(index);
            return -1;
        }
        return index;
    }

    public static void removeEditBox(final int index) {
        activeTags.remove(index);
        runOnUiThread(new Runnable() {
            @Override
            public void run() {
                CocosEditBox editBox = mEditBoxArray.get(index);
                if (editBox != null) {
                    mEditBoxArray.remove(index);
                    mFrameLayout.removeView(editBox);
                    Log.d(TAG, "remove EditBox");
                }
            }
        });
    }

    public static void setFont(final int index, final String fontName, final float fontSize){
        runOnUiThread(new Runnable() {
            @Override
            public void run() {
                CocosEditBox editBox = mEditBoxArray.get(index);
                if (editBox != null) {
                    Typeface tf;
                    if (!fontName.isEmpty()) {
                        if (fontName.endsWith(".ttf")) {
                            try {
                                tf = TypefaceHelper.get(mActivity.getContext(), fontName);
                            } catch (final Exception e) {
                                Log.e("EditBoxHelper", "error to create ttf type face: "
                                        + fontName);
                                // The file may not find, use system font.
                                tf  =  Typeface.create(fontName, Typeface.NORMAL);
                            }
                        } else {
                            tf  =  Typeface.create(fontName, Typeface.NORMAL);
                        }

                    }else{
                        tf = Typeface.DEFAULT;
                    }
                    // TODO: The font size is not the same across all the android devices...
                    if (fontSize >= 0){
                        editBox.setTextSize(TypedValue.COMPLEX_UNIT_PX,
                                fontSize);
                    }
                    editBox.setTypeface(tf);
                }
            }
        });
    }

    public static void setFontColor(final int index, final int red, final int green, final int blue, final int alpha){
        runOnUiThread(new Runnable() {
            @Override
            public void run() {
                CocosEditBox editBox = mEditBoxArray.get(index);
                if (editBox != null) {
                    editBox.setTextColor(Color.argb(alpha, red, green, blue));
                }
            }
        });
    }

    public static void setPlaceHolderText(final int index, final String text){
        runOnUiThread(new Runnable() {
            @Override
            public void run() {
                CocosEditBox editBox = mEditBoxArray.get(index);
                if (editBox != null) {
                    editBox.setHint(text);
                }
            }
        });
    }

    public static void setPlaceHolderTextColor(final int index, final int red, final int green, final int blue, final int alpha){
        runOnUiThread(new Runnable() {
            @Override
            public void run() {
                CocosEditBox editBox = mEditBoxArray.get(index);
                if (editBox != null) {
                    editBox.setHintTextColor(Color.argb(alpha, red, green, blue));
                }
            }
        });
    }

    public static void setMaxLength(final int index, final int maxLength) {
        runOnUiThread(new Runnable() {
            @Override
            public void run() {
                CocosEditBox editBox = mEditBoxArray.get(index);
                if (editBox != null) {
                    editBox.setMaxLength(maxLength);
                }
            }
        });
    }

    public static void setVisible(final int index, final boolean visible) {
        runOnUiThread(new Runnable() {
            @Override
            public void run() {
                CocosEditBox editBox = mEditBoxArray.get(index);
                if (editBox != null) {
                    editBox.setVisibility(visible ? View.VISIBLE : View.GONE);
                }
            }
        });
    }


    public static void setText(final int index, final String text){
        runOnUiThread(new Runnable() {
            @Override
            public void run() {
                CocosEditBox editBox = mEditBoxArray.get(index);
                if (editBox != null) {
                    editBox.setChangedTextProgrammatically(true);
                    editBox.setText(text);
                    int position = editBox.getText().length();
                    editBox.setSelection(position);
                }
            }
        });
    }

    public static void setReturnType(final int index, final int returnType) {
        runOnUiThread(new Runnable() {
            @Override
            public void run() {
                CocosEditBox editBox = mEditBoxArray.get(index);
                if (editBox != null) {
                    editBox.setReturnType(returnType);
                }
            }
        });
    }

    public static void setTextHorizontalAlignment(final int index, final int alignment) {
        runOnUiThread(new Runnable() {
            @Override
            public void run() {
                CocosEditBox editBox = mEditBoxArray.get(index);
                if (editBox != null) {
                    editBox.setTextHorizontalAlignment(alignment);
                }
            }
        });
    }

    public static void setInputMode(final int index, final int inputMode) {
        runOnUiThread(new Runnable() {
            @Override
            public void run() {
                CocosEditBox editBox = mEditBoxArray.get(index);
                if (editBox != null) {
                    editBox.setInputMode(inputMode);
                }
            }
        });
    }

    public static void setInputFlag(final int index, final int inputFlag) {
        runOnUiThread(new Runnable() {
            @Override
            public void run() {
                CocosEditBox editBox = mEditBoxArray.get(index);
                if (editBox != null) {
                    editBox.setInputFlag(inputFlag);
                }
            }
        });
    }


    public static void setEditBoxViewRect(final int index, final int left, final int top, final int maxWidth, final int maxHeight) {
        runOnUiThread(new Runnable() {
            @Override
            public void run() {
                CocosEditBox editBox = mEditBoxArray.get(index);
                if (editBox != null) {
                    editBox.setEditBoxViewRect(left, top, maxWidth, maxHeight);
                }
            }
        });
    }



    public static void openKeyboard(final int index) {
        final CocosActivity activity = mActivity;
        final CocosRenderSurfaceView view = activity == null ? null : activity.getRenderSurfaceView();
        if (view == null) return;
        final long epoch = view.getInputEpoch();
        runOnUiThread(new Runnable() {
            @Override
            public void run() {
                if (view.isInputCurrent(epoch)) openKeyboardOnUiThread(index);
            }
        });
    }

    private static void openKeyboardOnUiThread(int index) {
        if (mActivity == null || !CocosEngine.isActivityVisible()) return;
        if (Looper.myLooper() != Looper.getMainLooper()) {
            Log.e(TAG, "openKeyboardOnUiThread doesn't run on UI thread!");
            return;
        }

        final InputMethodManager imm = (InputMethodManager) mActivity.getContext().getSystemService(Context.INPUT_METHOD_SERVICE);
        CocosEditBox editBox = mEditBoxArray.get(index);
        if (null != editBox) {
            editBox.requestFocus();
            mActivity.getRenderSurfaceView().requestLayout();
            imm.showSoftInput(editBox, 0);
            mActivity.getRenderSurfaceView().setSoftKeyboardShown(true);
        }
    }

    private static void closeKeyboardOnUiThread(int index) {
        if (mActivity == null) return;
        if (Looper.myLooper() != Looper.getMainLooper()) {
            Log.e(TAG, "closeKeyboardOnUiThread doesn't run on UI thread!");
            return;
        }

        final InputMethodManager imm = (InputMethodManager) mActivity.getContext().getSystemService(Context.INPUT_METHOD_SERVICE);
        CocosEditBox editBox = mEditBoxArray.get(index);
        if (null != editBox) {
            imm.hideSoftInputFromWindow(editBox.getWindowToken(), 0);
            mActivity.getRenderSurfaceView().setSoftKeyboardShown(false);
            mActivity.getRenderSurfaceView().requestFocus();
            // can take effect after the render surface view has focus
            mActivity.hideVirtualButton();
        }
    }

    // Note that closeKeyboard will be invoked on GL thread
    public static void closeKeyboard(final int index) {
        runOnUiThread(new Runnable() {
            @Override
            public void run() {
                closeKeyboardOnUiThread(index);
            }
        });
    }
}
