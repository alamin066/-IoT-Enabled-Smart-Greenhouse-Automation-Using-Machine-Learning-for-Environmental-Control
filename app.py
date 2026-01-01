# app.py
import eventlet
eventlet.monkey_patch()

from flask import Flask, request, jsonify
from flask_socketio import SocketIO
import joblib
import numpy as np
import logging

logging.basicConfig(level=logging.INFO)

app = Flask(__name__)
socketio = SocketIO(app, cors_allowed_origins="*")

# Load model (make sure greenhouse_model.pkl exists)
model = joblib.load("greenhouse_model.pkl")

@app.route("/")
def home():
    return "RandomForest Greenhouse ML Server Running!"

@app.route("/predict", methods=["POST"])
def predict():
    data = request.json
    try:
        features = np.array([[data["temp"], data["humidity"], data["soil"], data["gas"], data["light"]]])
        # model.predict returns an array like [[1,0,1]] for multi-output
        prediction = model.predict(features)[0].tolist()
        resp = {"pump": int(prediction[0]), "fan": int(prediction[1]), "roof": int(prediction[2])}
        return jsonify(resp)
    except Exception as e:
        app.logger.exception("predict error")
        return jsonify({"error": str(e)}), 400

@socketio.on("sensor_data")
def handle_sensor(data):
    try:
        features = np.array([[data["temp"], data["humidity"], data["soil"], data["gas"], data["light"]]])
        prediction = model.predict(features)[0].tolist()
        socketio.emit("prediction", {"pump": int(prediction[0]), "fan": int(prediction[1]), "roof": int(prediction[2])})
    except Exception as e:
        app.logger.exception("socket predict error")

if __name__ == "__main__":
    # host=0.0.0.0 listens on all interfaces (so ESP can reach it)
    socketio.run(app, host="0.0.0.0", port=5000)
