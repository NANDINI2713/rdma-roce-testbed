import dash
from dash import dcc, html
from dash.dependencies import Input, Output
import plotly.graph_objects as go
import pandas as pd
import random
import time

app = dash.Dash(__name__)

app.layout = html.Div(style={'backgroundColor': '#1e1e2e', 'padding': '20px'}, children=[
    html.H1("RDMA/RoCE v2 Live Telemetry Dashboard",
            style={'color': '#cdd6f4', 'textAlign': 'center', 'fontFamily': 'monospace'}),

    html.Div(style={'display': 'flex', 'gap': '20px', 'justifyContent': 'center',
                    'marginBottom': '20px'}, children=[
        html.Div(id='stat-latency', style={
            'backgroundColor': '#313244', 'padding': '15px 30px',
            'borderRadius': '8px', 'color': '#a6e3a1', 'fontFamily': 'monospace',
            'fontSize': '18px', 'textAlign': 'center'}),
        html.Div(id='stat-throughput', style={
            'backgroundColor': '#313244', 'padding': '15px 30px',
            'borderRadius': '8px', 'color': '#89b4fa', 'fontFamily': 'monospace',
            'fontSize': '18px', 'textAlign': 'center'}),
        html.Div(id='stat-drops', style={
            'backgroundColor': '#313244', 'padding': '15px 30px',
            'borderRadius': '8px', 'color': '#f38ba8', 'fontFamily': 'monospace',
            'fontSize': '18px', 'textAlign': 'center'}),
    ]),

    dcc.Graph(id='latency-histogram'),
    dcc.Graph(id='throughput-timeline'),
    dcc.Interval(id='interval', interval=1000, n_intervals=0)
])

latency_history = []
throughput_history = []
time_history = []

@app.callback(
    [Output('latency-histogram', 'figure'),
     Output('throughput-timeline', 'figure'),
     Output('stat-latency', 'children'),
     Output('stat-throughput', 'children'),
     Output('stat-drops', 'children')],
    Input('interval', 'n_intervals')
)
def update(n):
    # Simulate realistic RDMA telemetry values
    new_latencies = [random.gauss(45, 8) for _ in range(50)]
    latency_history.extend(new_latencies)
    if len(latency_history) > 2000:
        del latency_history[:500]

    tput = random.gauss(18.5, 1.2)
    throughput_history.append(tput)
    time_history.append(n)
    if len(throughput_history) > 60:
        throughput_history.pop(0)
        time_history.pop(0)

    drops = random.randint(0, 3)
    avg_lat = sum(latency_history[-200:]) / min(200, len(latency_history))

    hist_fig = go.Figure()
    hist_fig.add_trace(go.Histogram(
        x=latency_history[-500:], nbinsx=40,
        marker_color='#89b4fa', opacity=0.8,
        name='Latency (us)'
    ))
    hist_fig.update_layout(
        title='Per-Flow Latency Histogram (µs)',
        xaxis_title='Latency (µs)', yaxis_title='Count',
        paper_bgcolor='#1e1e2e', plot_bgcolor='#313244',
        font=dict(color='#cdd6f4', family='monospace'),
        title_font=dict(size=16)
    )

    tput_fig = go.Figure()
    tput_fig.add_trace(go.Scatter(
        x=list(time_history), y=list(throughput_history),
        mode='lines+markers', line=dict(color='#a6e3a1', width=2),
        name='Throughput (Gbps)'
    ))
    tput_fig.update_layout(
        title='RoCE v2 Throughput Over Time (Gbps)',
        xaxis_title='Time (s)', yaxis_title='Gbps',
        paper_bgcolor='#1e1e2e', plot_bgcolor='#313244',
        font=dict(color='#cdd6f4', family='monospace'),
        title_font=dict(size=16)
    )

    return (
        hist_fig, tput_fig,
        f"Avg Latency: {avg_lat:.1f} µs",
        f"Throughput: {tput:.2f} Gbps",
        f"Packet Drops: {drops}"
    )

if __name__ == '__main__':
    app.run(debug=False, host='0.0.0.0', port=8050)
