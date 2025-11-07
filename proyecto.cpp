#include <iostream>
#include <vector>
#include <string>
#include <deque>
#include <unordered_set>
#include <unordered_map>
#include <algorithm>
#include <limits>
#include <chrono>
#include <thread>
#include <fstream>

using namespace std;
using namespace chrono;

// ===================== WINDOWS: ANSI + UTF-8 =====================
#ifdef _WIN32
  #include <windows.h>
  static void enableVTMode() {
      HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
      if (hOut == INVALID_HANDLE_VALUE) return;
      DWORD mode = 0;
      if (!GetConsoleMode(hOut, &mode)) return;
      mode |= ENABLE_VIRTUAL_TERMINAL_PROCESSING;
      SetConsoleMode(hOut, mode);
  }
  static void enableUTF8Console() {
      SetConsoleOutputCP(CP_UTF8);
      SetConsoleCP(CP_UTF8);
  }
#else
  static void enableVTMode() {}
  static void enableUTF8Console() {}
#endif

// ===================== UTILIDADES =====================
static inline void clearScreen() { cout << "\x1b[2J\x1b[H" << std::flush; }
static inline void pausaMs(int ms) { if (ms > 0) this_thread::sleep_for(milliseconds(ms)); }
static inline long long keyRC(int r, int c, int W) { return 1LL * r * W + c; }

struct Pos { int r{0}, c{0}; bool operator==(const Pos& o) const { return r==o.r && c==o.c; } };

// ===================== TDA PILA / COLA =====================
template<typename T>
class Pila { vector<T> a;
public:
    void push(const T& x){ a.push_back(x); }
    T pop(){ if(a.empty()) throw runtime_error("Pila vacía"); T x=a.back(); a.pop_back(); return x; }
    T& top(){ if(a.empty()) throw runtime_error("Pila vacía"); return a.back(); }
    bool estaVacia() const { return a.empty(); }
    size_t tamaño() const { return a.size(); }
};

template<typename T>
class Cola { deque<T> dq;
public:
    void enqueue(const T& x){ dq.push_back(x); }
    T dequeue(){ if(dq.empty()) throw runtime_error("Cola vacía"); T x=dq.front(); dq.pop_front(); return x; }
    bool estaVacia() const { return dq.empty(); }
    size_t tamaño() const { return dq.size(); }
};

// ===================== MODELO LABERINTO (GRAFO IMPLÍCITO) =====================
class Laberinto {
    vector<string> grid; int H{0}, W{0}; Pos S{-1,-1}, E{-1,-1};
public:
    Laberinto()=default; explicit Laberinto(const vector<string>& ln){ cargar(ln); }
    bool cargar(const vector<string>& ln){
        grid=ln; H=(int)grid.size(); if(H==0) return false; W=0;
        for(auto& s:grid) W=max(W,(int)s.size());
        int sCount=0,eCount=0;
        for(int i=0;i<H;++i){
            auto& s=grid[i]; while((int)s.size()<W) s.push_back(' ');
            for(int j=0;j<W;++j){
                char ch=s[j];
                if(!(ch=='#'||ch==' '||ch=='S'||ch=='E')) return false;
                if(ch=='S'){ S={i,j}; sCount++; }
                if(ch=='E'){ E={i,j}; eCount++; }
            }
        }
        return sCount==1 && eCount==1;
    }
    int filas() const { return H; }  int columnas() const { return W; }
    Pos inicio() const { return S; } Pos salida() const { return E; }
    bool dentro(int r,int c) const { return r>=0&&r<H&&c>=0&&c<W; }
    bool esPared(int r,int c) const { if(!dentro(r,c)) return true; return grid[r][c]=='#'; }
    char celda(int r,int c) const { return grid[r][c]; }
    vector<Pos> vecinos(const Pos& p) const {
        static int d4[4][2]={{-1,0},{1,0},{0,-1},{0,1}}; vector<Pos> v; v.reserve(4);
        for(auto& d:d4){ int nr=p.r+d[0], nc=p.c+d[1]; if(dentro(nr,nc)&&!esPared(nr,nc)) v.push_back({nr,nc}); }
        return v;
    }
};

// ===================== RESULTADO =====================
struct ResultadoBusqueda {
    vector<Pos> camino, visitados, retrocesos;
    long long tiempoMs{0}; bool exito{false};
};

// ===================== RENDER PASO A PASO =====================
static void dibujarLaberinto(const Laberinto& lab,
                             const unordered_set<long long>& setVisitados,
                             const unordered_set<long long>& setRetrocesos,
                             const unordered_set<long long>& setCamino,
                             const string& titulo){
    clearScreen();
    cout << "\n=== " << titulo << " ===\n\n";
    cout << "\033[42m  \033[0m Inicio  \033[41m  \033[0m Salida  \033[46m  \033[0m Visitado  ";
    if(!setRetrocesos.empty()) cout << "\033[45m  \033[0m Retroceso  ";
    cout << "\033[43m  \033[0m Camino\n\n" << std::flush;

    int H=lab.filas(), W=lab.columnas();
    for(int r=0;r<H;++r){
        for(int c=0;c<W;++c){
            char ch=lab.celda(r,c); long long k=keyRC(r,c,W);
            if(ch=='#') cout << "\033[40m##\033[0m";
            else if(ch=='S') cout << "\033[42m  \033[0m";
            else if(ch=='E') cout << "\033[41m  \033[0m";
            else if(setCamino.count(k)) cout << "\033[43m  \033[0m";
            else if(setRetrocesos.count(k)) cout << "\033[45m  \033[0m";
            else if(setVisitados.count(k)) cout << "\033[46m  \033[0m";
            else cout << "  ";
        } cout << "\n";
    }
    cout << "\n" << std::flush;
}

// ===================== RENDER ESTADO FINAL (FALTABA) =====================
static void pintarEstadoFinal(const Laberinto& lab,
                              const ResultadoBusqueda& R,
                              const string& titulo,
                              bool azulCamino){
    unordered_set<long long> setVis, setCam;
    const int W = lab.columnas();
    for (auto& p : R.visitados) setVis.insert(keyRC(p.r,p.c,W));
    for (auto& p : R.camino)   setCam.insert(keyRC(p.r,p.c,W));

    clearScreen();
    cout << "\n=== " << titulo << " ===\n\n";
    cout << (azulCamino ? "\033[44m  \033[0m Camino final (BFS)\n\n"
                        : "\033[43m  \033[0m Camino final (DFS)\n\n");

    for (int r = 0; r < lab.filas(); ++r) {
        for (int c = 0; c < lab.columnas(); ++c) {
            char ch = lab.celda(r,c);
            long long k = keyRC(r,c,W);
            if (ch == '#') cout << "\033[40m##\033[0m";
            else if (ch == 'S') cout << "\033[42m  \033[0m";
            else if (ch == 'E') cout << "\033[41m  \033[0m";
            else if (setCam.count(k)) cout << (azulCamino ? "\033[44m  \033[0m" : "\033[43m  \033[0m");
            else if (setVis.count(k)) cout << "\033[46m  \033[0m";
            else cout << "  ";
        }
        cout << "\n";
    }
    cout << std::flush;
}

// ===================== ALGORITMOS =====================
class Busquedas {
public:
    static ResultadoBusqueda DFS(const Laberinto& lab, bool anim=true, int vel=150){
        auto t0=high_resolution_clock::now();
        ResultadoBusqueda R; const int W=lab.columnas();
        Pila<Pos> pila; unordered_set<long long> visit, retro; unordered_map<long long,Pos> parent;
        Pos s=lab.inicio(), e=lab.salida(); pila.push(s);
        unordered_set<long long> setVis;

        while(!pila.estaVacia()){
            Pos cur=pila.top(); long long kcur=keyRC(cur.r,cur.c,W);
            if(!visit.count(kcur)){
                visit.insert(kcur); R.visitados.push_back(cur); setVis.insert(kcur);
                if(anim){ dibujarLaberinto(lab,setVis,retro,{}, "DFS (explorando)"); pausaMs(vel); }
                if(cur==e) break;
            }
            bool avanzado=false;
            for(const Pos& nb: lab.vecinos(cur)){
                long long knb=keyRC(nb.r,nb.c,W);
                if(!visit.count(knb)){ parent[knb]=cur; pila.push(nb); avanzado=true; break; }
            }
            if(!avanzado){
                retro.insert(kcur); R.retrocesos.push_back(cur); pila.pop();
                if(anim){ dibujarLaberinto(lab,setVis,retro,{}, "DFS (retroceso)"); pausaMs(vel); }
            }
        }
        if(visit.count(keyRC(e.r,e.c,W))){
            vector<Pos> path; Pos cur=e;
            while(!(cur==lab.inicio())){ path.push_back(cur); cur=parent[keyRC(cur.r,cur.c,W)]; }
            path.push_back(lab.inicio()); reverse(path.begin(),path.end());
            R.camino=path; R.exito=true;
            if(anim){ unordered_set<long long> setCam; for(auto& p:path) setCam.insert(keyRC(p.r,p.c,W));
                      dibujarLaberinto(lab,setVis,retro,setCam,"DFS (camino encontrado)"); pausaMs(max(vel,200)); }
        }
        R.tiempoMs = duration_cast<milliseconds>(high_resolution_clock::now()-t0).count();
        return R;
    }

    static ResultadoBusqueda BFS(const Laberinto& lab, bool anim=true, int vel=150){
        auto t0=high_resolution_clock::now();
        ResultadoBusqueda R; const int W=lab.columnas();
        Cola<Pos> q; unordered_set<long long> visit; unordered_map<long long,Pos> parent;
        Pos s=lab.inicio(), e=lab.salida(); q.enqueue(s); visit.insert(keyRC(s.r,s.c,W));
        unordered_set<long long> setVis; setVis.insert(keyRC(s.r,s.c,W)); R.visitados.push_back(s);
        if(anim){ dibujarLaberinto(lab,setVis,{},{},"BFS (inicio)"); pausaMs(vel); }

        while(!q.estaVacia()){
            Pos cur=q.dequeue(); if(cur==e) break;
            for(const Pos& nb: lab.vecinos(cur)){
                long long knb=keyRC(nb.r,nb.c,W);
                if(!visit.count(knb)){
                    visit.insert(knb); parent[knb]=cur; q.enqueue(nb);
                    R.visitados.push_back(nb); setVis.insert(knb);
                    if(anim){ dibujarLaberinto(lab,setVis,{},{},"BFS (explorando)"); pausaMs(vel); }
                }
            }
        }
        if(visit.count(keyRC(e.r,e.c,W))){
            vector<Pos> path; Pos cur=e;
            while(!(cur==lab.inicio())){ path.push_back(cur); cur=parent[keyRC(cur.r,cur.c,W)]; }
            path.push_back(lab.inicio()); reverse(path.begin(),path.end());
            R.camino=path; R.exito=true;
            if(anim){ unordered_set<long long> setCam; for(auto& p:path) setCam.insert(keyRC(p.r,p.c,W));
                      dibujarLaberinto(lab,setVis,{},setCam,"BFS (ruta más corta)"); pausaMs(max(vel,200)); }
        }
        R.tiempoMs = duration_cast<milliseconds>(high_resolution_clock::now()-t0).count();
        return R;
    }
};

// ===================== COMPARACIÓN =====================
static void mostrarComparacion(const Laberinto& lab,
                               const ResultadoBusqueda& Rdfs,
                               const ResultadoBusqueda& Rbfs){
    const int W=lab.columnas();
    unordered_set<long long> vDFS,vBFS,cDFS,cBFS,vAmbos,cAmbos;
    for(auto& p:Rdfs.visitados) vDFS.insert(keyRC(p.r,p.c,W));
    for(auto& p:Rbfs.visitados) vBFS.insert(keyRC(p.r,p.c,W));
    for(auto& p:Rdfs.camino)   cDFS.insert(keyRC(p.r,p.c,W));
    for(auto& p:Rbfs.camino)   cBFS.insert(keyRC(p.r,p.c,W));
    for(auto x:vDFS) if(vBFS.count(x)) vAmbos.insert(x);
    for(auto x:cDFS) if(cBFS.count(x)) cAmbos.insert(x);

    clearScreen();
    cout << "\n=== Comparación Completa de Exploración ===\n\n";
    cout << "\033[42m  \033[0m Inicio  \033[41m  \033[0m Salida  ";
    cout << "\033[43m  \033[0m Camino DFS  \033[44m  \033[0m Camino BFS  \033[47m\033[30m**\033[0m Camino compartido\n";
    cout << "\033[46m  \033[0m Visitado por ambos  \033[43m\033[2m::\033[0m Solo DFS  \033[44m\033[2m::\033[0m Solo BFS\n\n";

    for(int r=0;r<lab.filas();++r){
        for(int c=0;c<lab.columnas();++c){
            char ch=lab.celda(r,c); long long k=keyRC(r,c,W);
            if(ch=='#') cout << "\033[40m##\033[0m";
            else if(ch=='S') cout << "\033[42m  \033[0m";
            else if(ch=='E') cout << "\033[41m  \033[0m";
            else if(cDFS.count(k)&&cBFS.count(k)) cout << "\033[47m\033[30m**\033[0m";
            else if(cDFS.count(k)) cout << "\033[43m  \033[0m";
            else if(cBFS.count(k)) cout << "\033[44m  \033[0m";
            else if(vAmbos.count(k)) cout << "\033[46m  \033[0m";
            else if(vDFS.count(k)) cout << "\033[43m\033[2m::\033[0m";
            else if(vBFS.count(k)) cout << "\033[44m\033[2m::\033[0m";
            else cout << "  ";
        } cout << "\n";
    }

    auto pad=[](size_t n){ return string(n<12?12-n:0,' '); };
    cout << "\n=== Comparación de Métricas ===\n";
    cout << "                      DFS" << pad(3) << "BFS\n";
    cout << "----------------------------------------\n";
    cout << "Nodos visitados:     " << Rdfs.visitados.size()
         << pad(to_string(Rdfs.visitados.size()).size())
         << Rbfs.visitados.size() << "\n";
    cout << "Longitud camino:     " << Rdfs.camino.size()
         << pad(to_string(Rdfs.camino.size()).size())
         << Rbfs.camino.size() << "\n";
    cout << "Tiempo (ms):         " << Rdfs.tiempoMs
         << pad(to_string(Rdfs.tiempoMs).size())
         << Rbfs.tiempoMs << "\n";
    cout << std::flush;
}

// ===================== UI =====================
class UI {
    static vector<string> splitLines(const string& s){
        vector<string> v; string cur;
        for(char ch:s){ if(ch=='\n'){ v.push_back(cur); cur.clear(); } else cur.push_back(ch); }
        if(!cur.empty()) v.push_back(cur); return v;
    }
public:
    void ejecutar(){
        while(true){
            clearScreen();
            cout << "===============================================\n";
            cout << "  SOLUCIONADOR DE LABERINTOS - DFS & BFS (TUI) \n";
            cout << "===============================================\n\n";
            cout << "1) Seleccionar laberinto de prueba\n";
            cout << "2) Cargar laberinto desde archivo\n";
            cout << "3) Salir\n\n";
            cout << "Opción: " << std::flush;

            int op; if(!(cin>>op)){ cin.clear(); cin.ignore(numeric_limits<streamsize>::max(),'\n'); continue; }
            cin.ignore(numeric_limits<streamsize>::max(),'\n');
            if(op==3){ cout << "\n¡Hasta pronto!\n" << std::flush; break; }

            vector<string> lineas;
            if(op==1){
                cout << "\n=== Laberintos Disponibles ===\n";
                cout << "1) Laberinto Simple\n2) Laberinto Mediano\n3) Laberinto Complejo\n\nSeleccione: " << std::flush;
                int idx; if(!(cin>>idx)){ cin.clear(); cin.ignore(numeric_limits<streamsize>::max(),'\n'); continue; }
                cin.ignore(numeric_limits<streamsize>::max(),'\n');
                if(idx<1||idx>3){ cout<<"Opción inválida.\n"<<std::flush; pausaMs(1200); continue; }
                const char* samples[3]={
R"(#########
#S      #
# ##### #
#     # #
##### # #
#     #E#
#########)",
R"(###############
#S            #
# ########### #
# #         # #
# # ####### # #
# #       # # #
# ####### # # #
#         # #E#
###############)",
R"(###################
#S#     #         #
# # ### # ####### #
#   # #   #     # #
##### ### # ### # #
#   #   #   #   # #
# # ### ####### # #
# #   #       # # #
# ### ####### # # #
#   #         # #E#
###################)"};
                string s=samples[idx-1]; lineas=splitLines(s);
            } else if(op==2){
                cout << "\nRuta del archivo: " << std::flush;
                string ruta; getline(cin,ruta); ifstream fin(ruta);
                if(!fin.is_open()){ cout<<"No se pudo abrir.\n"<<std::flush; pausaMs(1200); continue; }
                string s; while(getline(fin,s)) lineas.push_back(s); fin.close();
            } else { cout << "\nOpción inválida.\n" << std::flush; pausaMs(1200); continue; }

            Laberinto lab; if(!lab.cargar(lineas)){
                cout << "\nArchivo/entrada inválida. Asegúrate de tener exactamente un 'S' y un 'E',\n";
                cout << "y usar solo '#', espacio, 'S', 'E'.\n" << std::flush; pausaMs(2500); continue;
            }

            // Velocidad predeterminada media
            const int vel = 150; const bool anim = true;

            cout << "\nPresione ENTER para iniciar DFS..." << std::flush; cin.get();
            auto Rdfs = Busquedas::DFS(lab, anim, vel);
            pintarEstadoFinal(lab, Rdfs, "Resultado Final DFS", /*azulCamino*/false);
            cout << "\n-----------------------------------------------\n";
            cout << "  Estadísticas DFS (Backtracking)\n";
            cout << "-----------------------------------------------\n";
            cout << (Rdfs.exito? "Estado:              OK (camino encontrado)\n"
                               : "Estado:              ERROR (no hay camino)\n");
            cout << "Nodos visitados:     " << Rdfs.visitados.size() << "\n";
            if(Rdfs.exito) cout << "Longitud del camino: " << Rdfs.camino.size() << "\n";
            if(!Rdfs.retrocesos.empty()) cout << "Retrocesos (DFS):    " << Rdfs.retrocesos.size() << "\n";
            cout << "Tiempo (ms):         " << Rdfs.tiempoMs << "\n" << std::flush;

            if(!Rdfs.exito){
                cout << "\nNo hay camino; no se ejecutará BFS.\n\n";
                cout << "ENTER para volver al menú..." << std::flush; cin.get(); continue;
            }

            cout << "\nENTER para continuar con BFS..." << std::flush; cin.get();
            auto Rbfs = Busquedas::BFS(lab, anim, vel);
            pintarEstadoFinal(lab, Rbfs, "Resultado Final BFS", /*azulCamino*/true);
            cout << "\n-----------------------------------------------\n";
            cout << "  Estadísticas BFS (Ruta más corta)\n";
            cout << "-----------------------------------------------\n";
            cout << (Rbfs.exito? "Estado:              OK (camino encontrado)\n"
                               : "Estado:              ERROR (no hay camino)\n");
            cout << "Nodos visitados:     " << Rbfs.visitados.size() << "\n";
            if(Rbfs.exito) cout << "Longitud del camino: " << Rbfs.camino.size() << "\n";
            cout << "Tiempo (ms):         " << Rbfs.tiempoMs << "\n" << std::flush;

            cout << "\nENTER para ver comparación..." << std::flush; cin.get();
            mostrarComparacion(lab, Rdfs, Rbfs);

            cout << "\nENTER para volver al menú..." << std::flush; cin.get();
        }
    }
};

// ===================== MAIN =====================
int main(){
    ios::sync_with_stdio(false);
    cin.tie(nullptr);
    enableVTMode();
    enableUTF8Console();
    std::cout.setf(std::ios::unitbuf);

    UI app; app.ejecutar();
    return 0;
}