package com.loljpg.calismaasistani;

import android.os.Bundle;
import com.getcapacitor.BridgeActivity;

public class MainActivity extends BridgeActivity {
    @Override
    public void onCreate(Bundle b) {
        registerPlugin(DaxenPlugin.class);
        super.onCreate(b);
    }
}
