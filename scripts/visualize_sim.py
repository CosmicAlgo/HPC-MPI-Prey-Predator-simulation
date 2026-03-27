import json
import matplotlib.pyplot as plt
from matplotlib.animation import FuncAnimation
import os

def animate_simulation(telemetry_path='sim_telemetry.json'):
    if not os.path.exists(telemetry_path):
        print(f"Error: {telemetry_path} not found. Run the simulation first.")
        return

    with open(telemetry_path, 'r') as f:
        data = json.load(f)

    days = [d['day'] for d in data['days']]
    prey = [d['prey'] for d in data['days']]
    preds = [d['predators'] for d in data['days']]

    fig, ax = plt.subplots(figsize=(10, 6))
    line_prey, = ax.plot([], [], label='Prey', color='blue', lw=2)
    line_pred, = ax.plot([], [], label='Predators', color='red', lw=2)
    
    ax.set_xlim(0, max(days))
    ax.set_ylim(0, max(max(prey), max(preds)) * 1.1)
    ax.set_xlabel('Day')
    ax.set_ylabel('Population')
    ax.set_title('Distributed Predator-Prey Simulation')
    ax.legend()
    ax.grid(True, alpha=0.3)

    def init():
        line_prey.set_data([], [])
        line_pred.set_data([], [])
        return line_prey, line_pred

    def update(frame):
        line_prey.set_data(days[:frame], prey[:frame])
        line_pred.set_data(days[:frame], preds[:frame])
        return line_prey, line_pred

    ani = FuncAnimation(fig, update, frames=len(days)+1,
                        init_func=init, blit=True, interval=100, repeat=False)

    plt.show()

if __name__ == '__main__':
    animate_simulation()
