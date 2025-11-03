#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <vector>
#include <iostream>
#include <cstdlib>
using namespace std;
using glm::vec3; using glm::mat4;

struct Object{GLuint vao,vbo;int n;vec3 color;vec3 pos;};
Object objs[3]; int sel=-1; bool aa=true;
float yaw=45, pitch=-20, dist=6; double lastX=0, lastY=0; bool dragging=false;
int W=1000, H=700;
GLuint shaderProg, pickProg;

const char* vs = "#version 330 core\nlayout(location=0) in vec3 a;\nuniform mat4 m,v,p;\nout vec3 worldPos;\nvoid main(){ worldPos = vec3(m * vec4(a,1.0)); gl_Position = p * v * vec4(worldPos,1.0); }";
const char* fs = "#version 330 core\nin vec3 worldPos; out vec4 FragColor;\nuniform vec3 c; uniform vec3 lightPos;\nvoid main(){ vec3 nx = normalize(cross(dFdx(worldPos), dFdy(worldPos))); vec3 L = normalize(lightPos - worldPos); float d = max(dot(nx,L), 0.0); vec3 col = c * (0.1 + 0.9 * d); FragColor = vec4(col,1.0); }";
const char* pickFs = "#version 330 core\nuniform vec3 id; out vec4 FragColor; void main(){ FragColor = vec4(id,1.0); }";

GLuint compileShader(GLenum t, const char* src){
    GLuint s = glCreateShader(t);
    glShaderSource(s,1,&src,nullptr);
    glCompileShader(s);
    return s;
}
GLuint linkProgram(const char* vs_src, const char* fs_src){
    GLuint vsS = compileShader(GL_VERTEX_SHADER, vs_src);
    GLuint fsS = compileShader(GL_FRAGMENT_SHADER, fs_src);
    GLuint p = glCreateProgram();
    glAttachShader(p, vsS);
    glAttachShader(p, fsS);
    glLinkProgram(p);
    glDeleteShader(vsS); glDeleteShader(fsS);
    return p;
}

void makeObj(int i, vec3 p, vec3 c) {
    float v[] = {
      
        -1,-1, 1,  1,-1, 1,  1, 1, 1,
        -1,-1, 1,  1, 1, 1,  -1, 1, 1,
   
        -1,-1,-1,  -1, 1,-1,  1, 1,-1,
        -1,-1,-1,  1, 1,-1,   1,-1,-1,
    
        -1,-1,-1,  -1,-1, 1,  -1, 1, 1,
        -1,-1,-1,  -1, 1, 1,  -1, 1,-1,
    
         1,-1,-1,   1, 1,-1,   1, 1, 1,
         1,-1,-1,   1, 1, 1,   1,-1, 1,
      
        -1,-1,-1,   1,-1,-1,   1,-1, 1,
        -1,-1,-1,   1,-1, 1,  -1,-1, 1,
      
        -1, 1,-1,  -1, 1, 1,   1, 1, 1,
        -1, 1,-1,   1, 1, 1,   1, 1,-1
    };

    objs[i].pos = p;
    objs[i].color = c;
    objs[i].n = 36; 

    glGenVertexArrays(1, &objs[i].vao);
    glGenBuffers(1, &objs[i].vbo);
    glBindVertexArray(objs[i].vao);
    glBindBuffer(GL_ARRAY_BUFFER, objs[i].vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(v), v, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 0, 0);
    glBindVertexArray(0);
}


void drawObjectShaded(const Object &o, const mat4 &view, const mat4 &proj, const vec3 &lightPos){
    glUseProgram(shaderProg);
    mat4 model = glm::translate(mat4(1.0f), o.pos);
    glUniformMatrix4fv(glGetUniformLocation(shaderProg,"m"),1,GL_FALSE,glm::value_ptr(model));
    glUniformMatrix4fv(glGetUniformLocation(shaderProg,"v"),1,GL_FALSE,glm::value_ptr(view));
    glUniformMatrix4fv(glGetUniformLocation(shaderProg,"p"),1,GL_FALSE,glm::value_ptr(proj));
    glUniform3fv(glGetUniformLocation(shaderProg,"c"),1,glm::value_ptr(o.color));
    glUniform3fv(glGetUniformLocation(shaderProg,"lightPos"),1,glm::value_ptr(lightPos));
    glBindVertexArray(o.vao);
    glDrawArrays(GL_TRIANGLES, 0, o.n);
    glBindVertexArray(0);
}

void drawObjectID(const Object &o, const mat4 &view, const mat4 &proj, const vec3 &idColor){
    glUseProgram(pickProg);
    mat4 model = glm::translate(mat4(1.0f), o.pos);
    glUniformMatrix4fv(glGetUniformLocation(pickProg,"m"),1,GL_FALSE,glm::value_ptr(model));
    glUniformMatrix4fv(glGetUniformLocation(pickProg,"v"),1,GL_FALSE,glm::value_ptr(view));
    glUniformMatrix4fv(glGetUniformLocation(pickProg,"p"),1,GL_FALSE,glm::value_ptr(proj));
    glUniform3fv(glGetUniformLocation(pickProg,"id"),1,glm::value_ptr(idColor));
    glBindVertexArray(o.vao);
    glDrawArrays(GL_TRIANGLES, 0, o.n);
    glBindVertexArray(0);
}

void cursorPosCallback(GLFWwindow* window, double x, double y){
    if(dragging){
        yaw += float(x - lastX) * 0.3f;
        pitch -= float(y - lastY) * 0.3f;
        if(pitch > 89.0f) pitch = 89.0f;
        if(pitch < -89.0f) pitch = -89.0f;
        lastX = x; lastY = y;
    }
}

void doPickAt(GLFWwindow* window, double mx, double my){

    float cx = dist * cos(glm::radians(pitch)) * sin(glm::radians(yaw));
    float cz = dist * cos(glm::radians(pitch)) * cos(glm::radians(yaw));
    float cy = dist * sin(glm::radians(pitch));
    vec3 camPos(cx, cy, cz);
    mat4 view = glm::lookAt(camPos, vec3(0,0,0), vec3(0,1,0));
    mat4 proj = glm::perspective(glm::radians(45.0f), (float)W / (float)H, 0.1f, 100.0f);

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0,0,W,H);
    glClearColor(0,0,0,1);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    for(int i=0;i<3;i++){
        float r = float(i+1) / 255.0f;
        drawObjectID(objs[i], view, proj, vec3(r,0.0f,0.0f));
    }

    glFlush();
    glFinish();

    int ix = (int)mx;
    int iy = H - 1 - (int)my;
    unsigned char px[3] = {0,0,0};
    glReadPixels(ix, iy, 1, 1, GL_RGB, GL_UNSIGNED_BYTE, px);

    int id = px[0]; 
    if(id >= 1 && id <= 3){
        sel = id - 1;
        objs[sel].color = vec3((float)rand()/RAND_MAX, (float)rand()/RAND_MAX, (float)rand()/RAND_MAX);
    }

}

void mouseButtonCallback(GLFWwindow* window, int button, int action, int mods){
    if(button == GLFW_MOUSE_BUTTON_LEFT){
        if(action == GLFW_PRESS){
            dragging = true;
            glfwGetCursorPos(window, &lastX, &lastY);
        } else {
            dragging = false;
        }
    } else if(button == GLFW_MOUSE_BUTTON_RIGHT){
        if(action == GLFW_PRESS){
            double mx, my;
            glfwGetCursorPos(window, &mx, &my);
            doPickAt(window, mx, my);
        }
    }
}

void keyCallback(GLFWwindow* window, int key, int sc, int action, int mods){
    if(action != GLFW_PRESS) return;
    if(key == GLFW_KEY_R){ yaw = 45; pitch = -20; dist = 6; }
    if(key == GLFW_KEY_A){ aa = !aa; if(aa) glEnable(GL_MULTISAMPLE); else glDisable(GL_MULTISAMPLE); }
}

int main(){
    if(!glfwInit()) return -1;
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR,3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR,3);
    glfwWindowHint(GLFW_SAMPLES,4);
    GLFWwindow* window = glfwCreateWindow(W,H,"Part2 Picking (fixed)", NULL, NULL);
    if(!window){ glfwTerminate(); return -1; }
    glfwMakeContextCurrent(window);
    if(!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)){ cerr<<"GLAD failed\n"; return -1; }

    glfwSetCursorPosCallback(window, cursorPosCallback);
    glfwSetMouseButtonCallback(window, mouseButtonCallback);
    glfwSetKeyCallback(window, keyCallback);

    shaderProg = linkProgram(vs, fs);
    pickProg = linkProgram(vs, pickFs);

    makeObj(0, vec3(-2,0,0), vec3(1,0,0));
    makeObj(1, vec3( 0,0,0), vec3(0,1,0));
    makeObj(2, vec3( 2,0,0), vec3(0,0,1));

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_MULTISAMPLE);

    while(!glfwWindowShouldClose(window)){
        glfwGetFramebufferSize(window, &W, &H);
        float cx = dist * cos(glm::radians(pitch)) * sin(glm::radians(yaw));
        float cz = dist * cos(glm::radians(pitch)) * cos(glm::radians(yaw));
        float cy = dist * sin(glm::radians(pitch));
        vec3 camPos(cx, cy, cz);
        mat4 view = glm::lookAt(camPos, vec3(0,0,0), vec3(0,1,0));
        mat4 proj = glm::perspective(glm::radians(45.0f), (float)W / (float)H, 0.1f, 100.0f);
        vec3 lightPos = camPos;

        glViewport(0,0,W,H);
        glClearColor(0.12f,0.12f,0.12f,1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        for(int i=0;i<3;i++) drawObjectShaded(objs[i], view, proj, lightPos);

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    glfwTerminate();
    return 0;
}
