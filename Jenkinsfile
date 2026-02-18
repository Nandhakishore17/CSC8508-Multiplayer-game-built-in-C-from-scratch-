pipeline {
    agent any

    stages {
        stage('Checkout') {
            steps {
                checkout scm
            }
        }

        stage('Configure') {
            steps {
                bat 'cmake --preset windows-vs-x64'
            }
        }

        stage('Build') {
            steps {
                bat 'cmake --build --preset windows-vs-x64'
            }
        }
    }

    post {
        success { echo 'Build completed successfully.' }
        failure { echo 'Build failed.' }
    }
}
