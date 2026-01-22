import socket
import os
import struct
import tkinter as tk
from tkinter import filedialog, messagebox, ttk

SERVER_IP = '127.0.0.1'  # Zmień na IP serwera Linux
SERVER_PORT = 8080


class CompressionClient:
    def __init__(self, root):
        self.root = root
        self.root.title("Klient Zdalnej Kompresji")
        self.root.geometry("450x300")

        self.files = []

        tk.Label(root, text="System Zdalnej Kompresji Plików", font=("Arial", 12, "bold")).pack(pady=10)

        self.btn_select = tk.Button(root, text="Wybierz pliki", command=self.select_files)
        self.btn_select.pack(pady=5)

        self.listbox = tk.Listbox(root, height=5, width=50)
        self.listbox.pack(pady=10)

        self.btn_send = tk.Button(root, text="Kompresuj na Serwerze",
                                  command=self.send_process, state=tk.DISABLED, bg="#4CAF50", fg="white")
        self.btn_send.pack(pady=10)

    def select_files(self):
        self.files = filedialog.askopenfilenames()
        if self.files:
            self.listbox.delete(0, tk.END)
            for f in self.files:
                self.listbox.insert(tk.END, os.path.basename(f))
            self.btn_send.config(state=tk.NORMAL)

    def send_process(self):
        try:
            s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
            s.settimeout(15)
            s.connect((SERVER_IP, SERVER_PORT))

            # 1. Wysyłamy liczbę plików
            s.sendall(struct.pack('!I', len(self.files)))

            for path in self.files:
                filename = os.path.basename(path).encode('utf-8')
                filesize = os.path.getsize(path)

                # Nagłówek: [Długość nazwy][Nazwa][Rozmiar danych]
                s.sendall(struct.pack('!I', len(filename)))
                s.sendall(filename)
                s.sendall(struct.pack('!I', filesize))

                with open(path, 'rb') as f:
                    s.sendall(f.read())

            # 2. Odbieranie wyniku
            raw_size = s.recv(4)
            if not raw_size: raise Exception("Serwer zerwał połączenie")
            archive_size = struct.unpack('!I', raw_size)[0]

            save_path = filedialog.asksaveasfilename(defaultextension=".tar.gz",
                                                     filetypes=[("Archiwum GZ", "*.tar.gz")])
            if not save_path: return

            received = 0
            with open(save_path, "wb") as f:
                while received < archive_size:
                    chunk = s.recv(4096)
                    if not chunk: break
                    f.write(chunk)
                    received += len(chunk)

            s.close()
            messagebox.showinfo("Sukces", f"Pobrano archiwum ({received} bajtów)")

        except Exception as e:
            messagebox.showerror("Błąd", f"Wystąpił problem: {e}")


if __name__ == "__main__":
    root = tk.Tk()
    app = CompressionClient(root)
    root.mainloop()