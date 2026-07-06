"""
Thermal Monitoring Dashboard

Pulls readings logged by the ESP32 firmware from Firebase Realtime Database
and displays temperature, current, and rate-of-rise over time.

Setup:
  pip install streamlit firebase-admin pandas plotly

Fill in your Firebase service account JSON path and database URL below
before running. Do not commit your service account key to GitHub.
"""

import streamlit as st
import pandas as pd
import plotly.graph_objects as go
import firebase_admin
from firebase_admin import credentials, db
from datetime import datetime

# ---------- CONFIG (fill in before running) ----------
FIREBASE_CRED_PATH = "serviceAccountKey.json"  # keep this out of git via .gitignore
FIREBASE_DB_URL = "https://YOUR_PROJECT.firebaseio.com"

TEMP_HARD_LIMIT_C = 55.0
RATE_WARNING_C_PER_MIN = 3.0

st.set_page_config(page_title="Thermal Monitoring Dashboard", layout="wide")


@st.cache_resource
def init_firebase():
    if not firebase_admin._apps:
        cred = credentials.Certificate(FIREBASE_CRED_PATH)
        firebase_admin.initialize_app(cred, {"databaseURL": FIREBASE_DB_URL})
    return db.reference("/readings")


def fetch_readings(ref):
    data = ref.get()
    if not data:
        return pd.DataFrame()

    rows = []
    for key, entry in data.items():
        row = {"key": key}
        row.update(entry)
        rows.append(row)

    df = pd.DataFrame(rows)
    if "timestamp" in df.columns:
        df["time"] = pd.to_datetime(df["timestamp"], unit="s")
        df = df.sort_values("time")
    return df


def main():
    st.title("Battery / Motor Thermal Monitoring Dashboard")
    st.caption(
        "Testbed data only - not validated against production EV hardware."
    )

    ref = init_firebase()
    df = fetch_readings(ref)

    if df.empty:
        st.warning("No readings found. Check the rig is running and logging to Firebase.")
        return

    temp_cols = [c for c in df.columns if c.startswith("temp_")]

    col1, col2, col3 = st.columns(3)
    latest = df.iloc[-1]
    col1.metric("Latest Max Temp (°C)", f"{max(latest[temp_cols]):.1f}")
    col2.metric("Latest Current (A)", f"{latest.get('current_A', 0):.2f}")
    col3.metric(
        "Relay Status",
        "ACTIVE" if latest.get("relay_active", False) else "OFF",
    )

    fig_temp = go.Figure()
    for col in temp_cols:
        fig_temp.add_trace(go.Scatter(x=df["time"], y=df[col], name=col))
    fig_temp.add_hline(
        y=TEMP_HARD_LIMIT_C,
        line_dash="dash",
        line_color="red",
        annotation_text="Hard limit",
    )
    fig_temp.update_layout(title="Temperature Over Time", yaxis_title="°C")
    st.plotly_chart(fig_temp, use_container_width=True)

    if "max_rate_C_per_min" in df.columns:
        fig_rate = go.Figure()
        fig_rate.add_trace(
            go.Scatter(x=df["time"], y=df["max_rate_C_per_min"], name="Rate of rise")
        )
        fig_rate.add_hline(
            y=RATE_WARNING_C_PER_MIN,
            line_dash="dash",
            line_color="orange",
            annotation_text="Warning threshold",
        )
        fig_rate.update_layout(
            title="Rate of Temperature Rise", yaxis_title="°C/min"
        )
        st.plotly_chart(fig_rate, use_container_width=True)

    if "current_A" in df.columns:
        fig_current = go.Figure()
        fig_current.add_trace(go.Scatter(x=df["time"], y=df["current_A"], name="Current"))
        fig_current.update_layout(title="Current Draw Over Time", yaxis_title="Amps")
        st.plotly_chart(fig_current, use_container_width=True)

    with st.expander("Raw data"):
        st.dataframe(df)


if __name__ == "__main__":
    main()
